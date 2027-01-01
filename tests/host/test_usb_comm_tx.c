/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <string.h>

#include <app/usb_comm_tx.h>

#include "test.h"

#define TEST_REPORT_ID (0x01)
#define TEST_REPORT_SIZE (64)
#define TEST_CHUNK_SIZE (TEST_REPORT_SIZE - 2)
#define SENTINEL (0xA5)

static void fill_payload(uint8_t *buf, uint32_t len, uint8_t seed)
{
	for (uint32_t i = 0; i < len; i++) {
		buf[i] = (uint8_t)(seed + i);
	}
}

static void check_report_payload(const uint8_t *report, const uint8_t *payload,
				 uint32_t offset, uint32_t len)
{
	CHECK_EQ(report[0], TEST_REPORT_ID);
	CHECK_EQ(report[1], len);
	CHECK_EQ(memcmp(report + 2, payload + offset, len), 0);
}

static void check_report_tail(const uint8_t *report, uint32_t used, uint8_t expected)
{
	for (uint32_t i = 2 + used; i < TEST_REPORT_SIZE; i++) {
		CHECK_EQ(report[i], expected);
	}
}

static void test_empty_payload_single_report(void)
{
	uint8_t payload[1] = { 0xEE };
	uint8_t report[TEST_REPORT_SIZE];
	struct usb_comm_tx tx;

	memset(report, SENTINEL, sizeof(report));
	usb_comm_tx_init(&tx, TEST_REPORT_ID, payload, 0);

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	CHECK_EQ(report[0], TEST_REPORT_ID);
	CHECK_EQ(report[1], 0);
	check_report_tail(report, 0, SENTINEL);

	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));
	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));
}

static void test_single_report_boundaries(void)
{
	uint8_t payload[TEST_CHUNK_SIZE];
	uint8_t report[TEST_REPORT_SIZE];
	struct usb_comm_tx tx;
	const uint32_t lengths[] = { 1, 61, 62 };

	fill_payload(payload, sizeof(payload), 0x10);

	for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
		uint32_t len = lengths[i];

		memset(report, SENTINEL, sizeof(report));
		usb_comm_tx_init(&tx, TEST_REPORT_ID, payload, len);

		CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
		check_report_payload(report, payload, 0, len);
		check_report_tail(report, len, SENTINEL);

		CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));
	}
}

static void test_split_payloads(void)
{
	uint8_t payload[200];
	uint8_t report[TEST_REPORT_SIZE];
	struct usb_comm_tx tx;

	fill_payload(payload, sizeof(payload), 0x20);

	/* 63 bytes -> two reports: 62 then 1. */
	memset(report, SENTINEL, sizeof(report));
	usb_comm_tx_init(&tx, TEST_REPORT_ID, payload, 63);

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	check_report_payload(report, payload, 0, 62);

	memset(report, SENTINEL, sizeof(report));
	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	check_report_payload(report, payload, 62, 1);
	check_report_tail(report, 1, SENTINEL);
	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));

	/* 124 bytes -> two full reports. */
	memset(report, SENTINEL, sizeof(report));
	usb_comm_tx_init(&tx, TEST_REPORT_ID, payload, 124);

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	check_report_payload(report, payload, 0, 62);
	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	check_report_payload(report, payload, 62, 62);
	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));

	/* 125 bytes -> 62, 62, 1. */
	memset(report, SENTINEL, sizeof(report));
	usb_comm_tx_init(&tx, TEST_REPORT_ID, payload, 125);

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	check_report_payload(report, payload, 0, 62);
	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	check_report_payload(report, payload, 62, 62);

	memset(report, SENTINEL, sizeof(report));
	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	check_report_payload(report, payload, 124, 1);
	check_report_tail(report, 1, SENTINEL);
	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));
}

static void test_larger_payload_and_assembly(void)
{
	uint8_t payload[300];
	uint8_t assembled[300];
	uint8_t report[TEST_REPORT_SIZE];
	struct usb_comm_tx tx;
	const uint32_t expected_chunks[] = { 62, 62, 62, 62, 52 };
	uint32_t total = 0;
	uint32_t reports = 0;

	fill_payload(payload, sizeof(payload), 0x33);

	usb_comm_tx_init(&tx, TEST_REPORT_ID, payload, sizeof(payload));

	while (usb_comm_tx_next(&tx, report, sizeof(report))) {
		CHECK(reports < sizeof(expected_chunks) / sizeof(expected_chunks[0]));
		if (reports >= sizeof(expected_chunks) / sizeof(expected_chunks[0])) {
			break;
		}

		uint32_t chunk = report[1];

		CHECK_EQ(report[0], TEST_REPORT_ID);
		CHECK_EQ(chunk, expected_chunks[reports]);
		CHECK(chunk <= TEST_CHUNK_SIZE);
		CHECK_EQ(memcmp(report + 2, payload + total, chunk), 0);
		memcpy(assembled + total, report + 2, chunk);
		total += chunk;
		reports++;
	}

	CHECK_EQ(reports, 5);
	CHECK_EQ(total, sizeof(payload));
	CHECK_EQ(memcmp(assembled, payload, sizeof(payload)), 0);
	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));
}

static void test_trailing_bytes_preserved_across_reports(void)
{
	uint8_t payload[63];
	uint8_t report[TEST_REPORT_SIZE];
	struct usb_comm_tx tx;

	fill_payload(payload, sizeof(payload), 0x44);

	memset(report, SENTINEL, sizeof(report));
	usb_comm_tx_init(&tx, TEST_REPORT_ID, payload, sizeof(payload));

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	check_report_payload(report, payload, 0, 62);

	/* Second report reuses the same buffer: bytes beyond the chunk remain
	 * whatever the previous report wrote there (no zero-fill).
	 */
	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	check_report_payload(report, payload, 62, 1);
	for (uint32_t i = 3; i < TEST_REPORT_SIZE; i++) {
		CHECK_EQ(report[i], payload[i - 2]);
	}
	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));
}

static void test_report_id_and_reinit(void)
{
	uint8_t payload[8];
	uint8_t next_payload[5];
	uint8_t report[TEST_REPORT_SIZE];
	struct usb_comm_tx tx;

	fill_payload(payload, sizeof(payload), 0x77);
	fill_payload(next_payload, sizeof(next_payload), 0x88);

	memset(report, SENTINEL, sizeof(report));
	usb_comm_tx_init(&tx, 0x14, payload, sizeof(payload));

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	CHECK_EQ(report[0], 0x14);
	CHECK_EQ(report[1], sizeof(payload));
	CHECK_EQ(memcmp(report + 2, payload, sizeof(payload)), 0);
	check_report_tail(report, sizeof(payload), SENTINEL);
	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));

	/* Re-initialising resets chunking state. */
	memset(report, SENTINEL, sizeof(report));
	usb_comm_tx_init(&tx, TEST_REPORT_ID, next_payload, sizeof(next_payload));

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	check_report_payload(report, next_payload, 0, sizeof(next_payload));
	check_report_tail(report, sizeof(next_payload), SENTINEL);
	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));
}

static void test_smaller_report_size(void)
{
	uint8_t payload[10];
	uint8_t report[8];
	struct usb_comm_tx tx;

	fill_payload(payload, sizeof(payload), 0x99);

	usb_comm_tx_init(&tx, TEST_REPORT_ID, payload, sizeof(payload));

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	CHECK_EQ(report[0], TEST_REPORT_ID);
	CHECK_EQ(report[1], 6);
	CHECK_EQ(memcmp(report + 2, payload, 6), 0);

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	CHECK_EQ(report[0], TEST_REPORT_ID);
	CHECK_EQ(report[1], 4);
	CHECK_EQ(memcmp(report + 2, payload + 6, 4), 0);
	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));
}

static void test_large_report_size_caps_chunk(void)
{
	uint8_t payload[300];
	uint8_t report[300];
	struct usb_comm_tx tx;

	fill_payload(payload, sizeof(payload), 0x5A);
	memset(report, SENTINEL, sizeof(report));

	usb_comm_tx_init(&tx, TEST_REPORT_ID, payload, sizeof(payload));

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	CHECK_EQ(report[1], 255);
	CHECK_EQ(memcmp(report + 2, payload, 255), 0);

	CHECK(usb_comm_tx_next(&tx, report, sizeof(report)));
	CHECK_EQ(report[1], 45);
	CHECK_EQ(memcmp(report + 2, payload + 255, 45), 0);
	CHECK(!usb_comm_tx_next(&tx, report, sizeof(report)));
}

int main(void)
{
	test_empty_payload_single_report();
	test_single_report_boundaries();
	test_split_payloads();
	test_larger_payload_and_assembly();
	test_trailing_bytes_preserved_across_reports();
	test_report_id_and_reinit();
	test_smaller_report_size();
	test_large_report_size_caps_chunk();

	TEST_RETURN();
}
