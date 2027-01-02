/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <app/eink_state_model.h>

#include "test.h"

#define SMALL_WIDTH 16
#define SMALL_HEIGHT 2
#define SMALL_RECORD_SIZE (EINK_STATE_HEADER_SIZE + 4U)

static const struct eink_state_info fixture_info = {
	.id = 0x11223344U,
	.threshold = 200U,
	.invert = true,
	.dither = false,
};

static void test_init_validation(void)
{
	uint8_t record[SMALL_RECORD_SIZE];
	struct eink_state_model m = {
		.record = record,
		.record_size = 123,
		.width = 7,
		.height = 9,
		.present = true,
		.info = { .id = 99, .threshold = 1, .invert = true, .dither = true },
	};
	const struct eink_state_model sentinel = m;

	CHECK(!eink_state_model_init(NULL, record, sizeof(record), SMALL_WIDTH, SMALL_HEIGHT));
	CHECK(!eink_state_model_init(&m, NULL, sizeof(record), SMALL_WIDTH, SMALL_HEIGHT));
	CHECK(!eink_state_model_init(&m, record, sizeof(record), 0, SMALL_HEIGHT));
	CHECK(!eink_state_model_init(&m, record, sizeof(record), 12, SMALL_HEIGHT));
	CHECK(!eink_state_model_init(&m, record, sizeof(record), SMALL_WIDTH, 0));
	/* One byte short of header + frame. */
	CHECK(!eink_state_model_init(&m, record, SMALL_RECORD_SIZE - 1U, SMALL_WIDTH,
				     SMALL_HEIGHT));
	CHECK_EQ(memcmp(&m, &sentinel, sizeof(m)), 0);

	/* A larger buffer than required is accepted. */
	uint8_t large[SMALL_RECORD_SIZE + 3];

	CHECK(eink_state_model_init(&m, large, sizeof(large), SMALL_WIDTH, SMALL_HEIGHT));
	CHECK_EQ(m.record, large);
	CHECK_EQ(m.record_size, sizeof(large));
	CHECK_EQ(m.width, SMALL_WIDTH);
	CHECK_EQ(m.height, SMALL_HEIGHT);
	CHECK_EQ(m.present, false);
	CHECK_EQ(m.info.id, 0);
	CHECK_EQ(m.info.threshold, EINK_STATE_DEFAULT_THRESHOLD);
	CHECK_EQ(m.info.invert, false);
	CHECK_EQ(m.info.dither, false);
	CHECK_EQ(eink_state_model_present(&m), false);
	CHECK(eink_state_model_info(&m) == NULL);
	CHECK(eink_state_model_bits(&m) == NULL);
	CHECK(eink_state_model_record(&m) == large);
	CHECK_EQ(eink_state_model_record_size(&m), SMALL_RECORD_SIZE);
}

static void test_accessors_null_model(void)
{
	CHECK_EQ(eink_state_model_present(NULL), false);
	CHECK(eink_state_model_info(NULL) == NULL);
	CHECK(eink_state_model_bits(NULL) == NULL);
	CHECK(eink_state_model_record(NULL) == NULL);
	CHECK_EQ(eink_state_model_record_size(NULL), 0);
	CHECK(!eink_state_model_load(NULL));
	CHECK(!eink_state_model_set_full(NULL, &fixture_info, (const uint8_t *)"x", 4));
	CHECK(!eink_state_model_set_region(NULL, 0, 0, 8, 1, (const uint8_t *)"x", 1, NULL));
}

static void test_set_full_writes_documented_record(void)
{
	const uint8_t bits[] = { 0x12, 0x34, 0x56, 0x78 };
	const uint8_t expected[] = {
		0x45, 0x49, 0x4E, 0x4B, 0x01, 0x01, 0x10, 0x00, 0x02, 0x00, 0xC8, 0x00,
		0x44, 0x33, 0x22, 0x11, 0x00, 0x00, 0x00, 0x00, 0x85, 0xD3, 0x69, 0xAB,
		0x12, 0x34, 0x56, 0x78,
	};
	uint8_t record[SMALL_RECORD_SIZE];
	struct eink_state_model m = { 0 };

	memset(record, 0xAA, sizeof(record));
	CHECK(eink_state_model_init(&m, record, sizeof(record), SMALL_WIDTH, SMALL_HEIGHT));
	CHECK(eink_state_model_set_full(&m, &fixture_info, bits, sizeof(bits)));
	CHECK_EQ(memcmp(record, expected, sizeof(expected)), 0);
	CHECK_EQ(eink_state_model_present(&m), true);
	CHECK(eink_state_model_info(&m) != NULL);
	CHECK_EQ(eink_state_model_info(&m)->id, fixture_info.id);
	CHECK_EQ(eink_state_model_info(&m)->threshold, fixture_info.threshold);
	CHECK_EQ(eink_state_model_info(&m)->invert, true);
	CHECK_EQ(eink_state_model_info(&m)->dither, false);
	CHECK(eink_state_model_bits(&m) == record + EINK_STATE_HEADER_SIZE);
	CHECK_EQ(memcmp(eink_state_model_bits(&m), bits, sizeof(bits)), 0);
}

static void test_set_full_validation_leaves_state_untouched(void)
{
	const uint8_t bits[] = { 0x12, 0x34, 0x56, 0x78 };
	uint8_t record[SMALL_RECORD_SIZE];
	uint8_t before[sizeof(record)];
	struct eink_state_model m = { 0 };
	struct eink_state_info info = fixture_info;

	CHECK(eink_state_model_init(&m, record, sizeof(record), SMALL_WIDTH, SMALL_HEIGHT));
	CHECK(eink_state_model_set_full(&m, &fixture_info, bits, sizeof(bits)));
	memcpy(before, record, sizeof(before));
	struct eink_state_model sentinel = m;

	CHECK(!eink_state_model_set_full(&m, &info, bits, sizeof(bits) - 1U));
	CHECK(!eink_state_model_set_full(&m, &info, bits, sizeof(bits) + 1U));
	CHECK(!eink_state_model_set_full(&m, NULL, bits, sizeof(bits)));
	CHECK(!eink_state_model_set_full(&m, &info, NULL, sizeof(bits)));
	info.threshold = UINT16_MAX + 1U;
	CHECK(!eink_state_model_set_full(&m, &info, bits, sizeof(bits)));
	CHECK_EQ(memcmp(record, before, sizeof(record)), 0);
	CHECK_EQ(memcmp(&m, &sentinel, sizeof(m)), 0);

	/* An unbound model rejects updates. */
	info.threshold = 200U;
	struct eink_state_model unbound = { 0 };

	CHECK(!eink_state_model_set_full(&unbound, &info, bits, sizeof(bits)));
	CHECK_EQ(unbound.present, false);
}

static void test_load_roundtrip_and_validation(void)
{
	const uint8_t bits[] = { 0x12, 0x34, 0x56, 0x78 };
	uint8_t record[SMALL_RECORD_SIZE];
	struct eink_state_model writer = { 0 };
	struct eink_state_model reader = { 0 };
	uint8_t saved[sizeof(record)];

	CHECK(eink_state_model_init(&writer, record, sizeof(record), SMALL_WIDTH, SMALL_HEIGHT));
	CHECK(eink_state_model_set_full(&writer, &fixture_info, bits, sizeof(bits)));
	memcpy(saved, record, sizeof(saved));

	/* Fresh model over the persisted bytes accepts the record. */
	CHECK(eink_state_model_init(&reader, record, sizeof(record), SMALL_WIDTH, SMALL_HEIGHT));
	CHECK(eink_state_model_load(&reader));
	CHECK_EQ(reader.present, true);
	CHECK_EQ(reader.info.id, fixture_info.id);
	CHECK_EQ(reader.info.threshold, fixture_info.threshold);
	CHECK_EQ(reader.info.invert, true);
	CHECK_EQ(reader.info.dither, false);
	CHECK_EQ(memcmp(eink_state_model_bits(&reader), bits, sizeof(bits)), 0);

	/* A zeroed buffer is not a valid record. */
	memset(record, 0, sizeof(record));
	CHECK(!eink_state_model_load(&reader));
	CHECK_EQ(reader.present, false);
	CHECK(eink_state_model_info(&reader) == NULL);
	/* Failure keeps the previously loaded metadata. */
	CHECK_EQ(reader.info.id, fixture_info.id);
	CHECK_EQ(reader.info.threshold, fixture_info.threshold);
	CHECK_EQ(reader.info.invert, true);

	/* Each header field is validated; restore the valid bytes per case. */
	struct {
		size_t offset;
		uint8_t value;
	} corruptions[] = {
		{ 0, 0x00 },  /* magic */
		{ 3, 0x00 },  /* magic */
		{ 4, 0x02 },  /* version */
		{ 5, 0x04 },  /* unknown flag */
		{ 6, 0x20 },  /* width */
		{ 8, 0x03 },  /* height */
		{ 16, 0x01 }, /* reserved */
		{ 19, 0x01 }, /* reserved */
		{ 20, 0x00 }, /* crc */
		{ 27, 0x79 }, /* frame bit */
	};

	for (size_t i = 0; i < sizeof(corruptions) / sizeof(corruptions[0]); i++) {
		memcpy(record, saved, sizeof(record));
		record[corruptions[i].offset] = corruptions[i].value;
		CHECK(!eink_state_model_load(&reader));
		CHECK_EQ(reader.present, false);
	}

	/* A valid record with dither set loads the flag. */
	memcpy(record, saved, sizeof(record));
	struct eink_state_info dither_info = fixture_info;

	dither_info.dither = true;
	CHECK(eink_state_model_set_full(&writer, &dither_info, bits, sizeof(bits)));
	CHECK(eink_state_model_load(&reader));
	CHECK_EQ(reader.info.invert, true);
	CHECK_EQ(reader.info.dither, true);

	/* Geometry mismatch between the bound model and the record fails. */
	uint8_t other[EINK_STATE_HEADER_SIZE + 8];
	struct eink_state_model mismatched = { 0 };

	memcpy(other, record, EINK_STATE_HEADER_SIZE);
	memset(other + EINK_STATE_HEADER_SIZE, 0, 8);
	CHECK(eink_state_model_init(&mismatched, other, sizeof(other), 32, 2));
	CHECK(!eink_state_model_load(&mismatched));
	CHECK_EQ(mismatched.present, false);
}

static void test_set_region_copies_only_the_region(void)
{
	const uint8_t base[] = {
		0x00, 0x01, 0x02, 0x03, 0x10, 0x11, 0x12, 0x13,
		0x20, 0x21, 0x22, 0x23, 0x30, 0x31, 0x32, 0x33,
	};
	const uint8_t patch[] = { 0xAA, 0xBB, 0xCC, 0xDD };
	const uint8_t expected[] = {
		0x00, 0x01, 0x02, 0x03, 0x10, 0xAA, 0xBB, 0x13,
		0x20, 0xCC, 0xDD, 0x23, 0x30, 0x31, 0x32, 0x33,
	};
	uint8_t record[EINK_STATE_HEADER_SIZE + 16U];
	struct eink_state_model m = { 0 };

	/* 32x4 frame: four bytes per row; patch bytes 1..2 of rows 1..2. */
	CHECK(eink_state_model_init(&m, record, sizeof(record), 32, 4));
	CHECK(eink_state_model_set_full(&m, &fixture_info, base, sizeof(base)));
	CHECK_EQ(memcmp(eink_state_model_bits(&m), base, sizeof(base)), 0);

	CHECK(eink_state_model_set_region(&m, 8, 1, 16, 2, patch, sizeof(patch), NULL));
	CHECK_EQ(memcmp(eink_state_model_bits(&m), expected, sizeof(expected)), 0);
	/* Metadata is preserved when info is NULL. */
	CHECK_EQ(m.info.id, fixture_info.id);
	CHECK_EQ(m.info.threshold, fixture_info.threshold);
	CHECK_EQ(m.info.invert, true);

	/* Region metadata replaces the stored metadata when provided. */
	struct eink_state_info next = {
		.id = 7,
		.threshold = 64,
		.invert = false,
		.dither = true,
	};

	CHECK(eink_state_model_set_region(&m, 0, 0, 8, 1, patch, 1, &next));
	CHECK_EQ(m.info.id, next.id);
	CHECK_EQ(m.info.threshold, next.threshold);
	CHECK_EQ(m.info.invert, false);
	CHECK_EQ(m.info.dither, true);
	CHECK_EQ(m.record[EINK_STATE_HEADER_SIZE], 0xAA);

	/* The far corner of the frame is addressable. */
	CHECK(eink_state_model_set_region(&m, 24, 3, 8, 1, patch, 1, NULL));
	CHECK_EQ(m.record[EINK_STATE_HEADER_SIZE + 15U], 0xAA);

	/* The rewritten record still loads from a fresh model. */
	struct eink_state_model reader = { 0 };

	CHECK(eink_state_model_init(&reader, record, sizeof(record), 32, 4));
	CHECK(eink_state_model_load(&reader));
	CHECK_EQ(reader.info.id, next.id);
	CHECK_EQ(reader.info.dither, true);
}

static void test_set_region_without_prior_full_update(void)
{
	const uint8_t patch[] = { 0x77 };
	uint8_t record[SMALL_RECORD_SIZE];
	struct eink_state_model m = { 0 };

	memset(record, 0xEE, sizeof(record));
	CHECK(eink_state_model_init(&m, record, sizeof(record), SMALL_WIDTH, SMALL_HEIGHT));
	CHECK(!eink_state_model_present(&m));

	/* Region update works without prior state and keeps the default info. */
	CHECK(eink_state_model_set_region(&m, 8, 0, 8, 1, patch, sizeof(patch), NULL));
	CHECK_EQ(m.present, true);
	CHECK_EQ(m.info.id, 0);
	CHECK_EQ(m.info.threshold, EINK_STATE_DEFAULT_THRESHOLD);
	CHECK_EQ(m.info.invert, false);
	CHECK_EQ(m.info.dither, false);
	const uint8_t expected[] = { 0xEE, 0x77, 0xEE, 0xEE };

	CHECK_EQ(memcmp(eink_state_model_bits(&m), expected, sizeof(expected)), 0);
}

static void test_set_region_validation_leaves_state_untouched(void)
{
	const uint8_t base[] = { 0x01, 0x02, 0x03, 0x04 };
	const uint8_t patch[] = { 0x11, 0x22, 0x33, 0x44 };
	uint8_t record[EINK_STATE_HEADER_SIZE + 4U];
	uint8_t before[sizeof(record)];
	struct eink_state_model m = { 0 };
	struct eink_state_info bad_info = fixture_info;

	CHECK(eink_state_model_init(&m, record, sizeof(record), 16, 2));
	CHECK(eink_state_model_set_full(&m, &fixture_info, base, sizeof(base)));
	memcpy(before, record, sizeof(before));
	struct eink_state_model sentinel = m;

	/* Unaligned x and width are rejected. */
	CHECK(!eink_state_model_set_region(&m, 4, 0, 8, 1, patch, 1, NULL));
	CHECK(!eink_state_model_set_region(&m, 0, 0, 12, 1, patch, 2, NULL));
	/* Zero size. */
	CHECK(!eink_state_model_set_region(&m, 0, 0, 0, 1, patch, 0, NULL));
	CHECK(!eink_state_model_set_region(&m, 0, 0, 8, 0, patch, 0, NULL));
	/* Out of bounds, including uint16_t wrap-around candidates. */
	CHECK(!eink_state_model_set_region(&m, 8, 0, 16, 1, patch, 2, NULL));
	CHECK(!eink_state_model_set_region(&m, 0, 1, 8, 2, patch, 2, NULL));
	CHECK(!eink_state_model_set_region(&m, 65528, 0, 16, 1, patch, 2, NULL));
	CHECK(!eink_state_model_set_region(&m, 0, 65535, 8, 2, patch, 2, NULL));
	/* Length mismatch. */
	CHECK(!eink_state_model_set_region(&m, 0, 0, 8, 1, patch, 2, NULL));
	CHECK(!eink_state_model_set_region(&m, 0, 0, 8, 2, patch, 1, NULL));
	/* NULL bits and oversized threshold. */
	CHECK(!eink_state_model_set_region(&m, 0, 0, 8, 1, NULL, 1, NULL));
	bad_info.threshold = UINT16_MAX + 1U;
	CHECK(!eink_state_model_set_region(&m, 0, 0, 8, 1, patch, 1, &bad_info));

	CHECK_EQ(memcmp(record, before, sizeof(record)), 0);
	CHECK_EQ(memcmp(&m, &sentinel, sizeof(m)), 0);
}

static void test_full_panel_geometry(void)
{
	static uint8_t record[EINK_STATE_HEADER_SIZE + 128U / 8U * 296U];
	static const uint8_t bits[128U / 8U * 296U] = { 0 };
	struct eink_state_model m = { 0 };

	CHECK(eink_state_model_init(&m, record, sizeof(record), 128, 296));
	CHECK_EQ(eink_state_model_record_size(&m), sizeof(record));
	CHECK(eink_state_model_set_full(&m, &fixture_info, bits, sizeof(bits)));
	CHECK(eink_state_model_set_region(&m, 24, 40, 32, 8, bits, 32U / 8U * 8U, NULL));

	struct eink_state_model reader = { 0 };

	CHECK(eink_state_model_init(&reader, record, sizeof(record), 128, 296));
	CHECK(eink_state_model_load(&reader));
	CHECK_EQ(reader.info.id, fixture_info.id);
	CHECK_EQ(reader.info.threshold, fixture_info.threshold);
}

int main(void)
{
	test_init_validation();
	test_accessors_null_model();
	test_set_full_writes_documented_record();
	test_set_full_validation_leaves_state_untouched();
	test_load_roundtrip_and_validation();
	test_set_region_copies_only_the_region();
	test_set_region_without_prior_full_update();
	test_set_region_validation_leaves_state_untouched();
	test_full_panel_geometry();

	TEST_RETURN();
}
