/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <string.h>

#include <app/usb_comm_frame.h>

#include "test.h"

static void test_single_packet_and_fresh_message(void)
{
	uint8_t buf[16];
	struct usb_comm_frame frame;
	const uint8_t first[] = { 3, 'a', 'b', 'c', 0, 0 };
	const uint8_t second[] = { 2, 'x', 'y', 0 };

	usb_comm_frame_init(&frame, buf, sizeof(buf));

	CHECK_EQ(usb_comm_frame_push(&frame, first, sizeof(first)), USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 3);
	CHECK(usb_comm_frame_data(&frame) != NULL);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "abc", 3), 0);

	CHECK_EQ(usb_comm_frame_push(&frame, second, sizeof(second)), USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 2);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "xy", 2), 0);
}

static void test_multi_packet_reassembly(void)
{
	uint8_t buf[256];
	uint8_t chunk1[63];
	uint8_t chunk2[63];
	uint8_t chunk3[10];
	uint8_t chunk4[63];
	uint8_t chunk5[6];
	uint8_t expected1[129];
	uint8_t expected2[65];
	struct usb_comm_frame frame;

	for (uint32_t i = 0; i < 62; i++) {
		chunk1[1 + i] = (uint8_t)i;
		chunk2[1 + i] = (uint8_t)(62 + i);
	}
	chunk1[0] = 62;
	chunk2[0] = 62;

	chunk3[0] = 5;
	for (uint32_t i = 0; i < 5; i++) {
		chunk3[1 + i] = (uint8_t)(124 + i);
	}
	for (uint32_t i = 6; i < sizeof(chunk3); i++) {
		chunk3[i] = 0xCC;
	}

	for (uint32_t i = 0; i < 129; i++) {
		expected1[i] = (uint8_t)i;
	}

	usb_comm_frame_init(&frame, buf, sizeof(buf));

	CHECK_EQ(usb_comm_frame_push(&frame, chunk1, sizeof(chunk1)), USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_len(&frame), 62);
	CHECK_EQ(usb_comm_frame_push(&frame, chunk2, sizeof(chunk2)), USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_len(&frame), 124);
	CHECK_EQ(usb_comm_frame_push(&frame, chunk3, sizeof(chunk3)), USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 129);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), expected1, sizeof(expected1)), 0);

	chunk4[0] = 62;
	for (uint32_t i = 0; i < 62; i++) {
		chunk4[1 + i] = (uint8_t)(150 + i);
	}
	chunk5[0] = 3;
	chunk5[1] = 'e';
	chunk5[2] = 'n';
	chunk5[3] = 'd';
	chunk5[4] = 0;
	chunk5[5] = 0;

	for (uint32_t i = 0; i < 62; i++) {
		expected2[i] = (uint8_t)(150 + i);
	}
	expected2[62] = 'e';
	expected2[63] = 'n';
	expected2[64] = 'd';

	CHECK_EQ(usb_comm_frame_push(&frame, chunk4, sizeof(chunk4)), USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_len(&frame), 62);
	CHECK_EQ(usb_comm_frame_push(&frame, chunk5, sizeof(chunk5)), USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 65);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), expected2, sizeof(expected2)), 0);
}

static void test_boundary_and_zero_length_chunk(void)
{
	uint8_t buf[32];
	struct usb_comm_frame frame;
	const uint8_t full_chunk[] = { 3, 'a', 'b', 'c' };
	const uint8_t zero_chunk[] = { 0, 0x55 };
	const uint8_t exact_zero[] = { 0 };

	usb_comm_frame_init(&frame, buf, sizeof(buf));

	CHECK_EQ(usb_comm_frame_push(&frame, full_chunk, sizeof(full_chunk)),
		 USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_len(&frame), 3);
	CHECK_EQ(usb_comm_frame_push(&frame, zero_chunk, sizeof(zero_chunk)),
		 USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 3);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "abc", 3), 0);

	CHECK_EQ(usb_comm_frame_push(&frame, zero_chunk, sizeof(zero_chunk)),
		 USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 0);

	CHECK_EQ(usb_comm_frame_push(&frame, exact_zero, sizeof(exact_zero)),
		 USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_len(&frame), 0);
}

static void test_invalid_header_preserves_state(void)
{
	uint8_t buf[32];
	struct usb_comm_frame frame;
	const uint8_t chunk[] = { 2, 'h', 'i' };
	const uint8_t invalid[] = { 5, 1, 2, 3 };
	const uint8_t tail[] = { 2, '!', '?', 0 };

	usb_comm_frame_init(&frame, buf, sizeof(buf));
	CHECK_EQ(usb_comm_frame_push(&frame, chunk, sizeof(chunk)), USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_len(&frame), 2);

	CHECK_EQ(usb_comm_frame_push(&frame, invalid, sizeof(invalid)),
		 USB_COMM_FRAME_INVALID);
	CHECK_EQ(usb_comm_frame_len(&frame), 2);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "hi", 2), 0);

	CHECK_EQ(usb_comm_frame_push(&frame, tail, sizeof(tail)), USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 4);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "hi!?", 4), 0);
}

static void test_overflow_and_boundary(void)
{
	uint8_t buf[10];
	uint8_t small_buf[8];
	struct usb_comm_frame frame;
	const uint8_t first[] = { 4, 'a', 'b', 'c', 'd' };
	const uint8_t boundary[] = { 5, 'e', 'f', 'g', 'h', 'i' };
	const uint8_t too_many[] = { 1, 'z' };
	const uint8_t fresh[] = { 2, 'o', 'k', 0 };
	const uint8_t five[] = { 5, 1, 2, 3, 4, 5 };
	const uint8_t padded[] = { 2, 'x', 'y', 0 };

	usb_comm_frame_init(&frame, buf, sizeof(buf));
	CHECK_EQ(usb_comm_frame_push(&frame, first, sizeof(first)), USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_len(&frame), 4);

	/* 4 + 6 == capacity: boundary is accepted. */
	CHECK_EQ(usb_comm_frame_push(&frame, boundary, sizeof(boundary)),
		 USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_len(&frame), 9);

	CHECK_EQ(usb_comm_frame_push(&frame, too_many, sizeof(too_many)),
		 USB_COMM_FRAME_OVERFLOW);
	CHECK_EQ(usb_comm_frame_len(&frame), 0);

	CHECK_EQ(usb_comm_frame_push(&frame, fresh, sizeof(fresh)), USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 2);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "ok", 2), 0);

	/* Full packet length (not payload length) drives the overflow check. */
	usb_comm_frame_init(&frame, small_buf, sizeof(small_buf));
	CHECK_EQ(usb_comm_frame_push(&frame, five, sizeof(five)), USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_len(&frame), 5);
	CHECK_EQ(usb_comm_frame_push(&frame, padded, sizeof(padded)),
		 USB_COMM_FRAME_OVERFLOW);
	CHECK_EQ(usb_comm_frame_len(&frame), 0);
}

static void test_empty_packet_invalid(void)
{
	uint8_t buf[16];
	struct usb_comm_frame frame;
	const uint8_t chunk[] = { 2, 'a', 'b' };
	const uint8_t padded[] = { 1, '!', 0 };

	memset(buf, 0xAA, sizeof(buf));
	usb_comm_frame_init(&frame, buf, sizeof(buf));
	CHECK_EQ(usb_comm_frame_push(&frame, NULL, 0), USB_COMM_FRAME_INVALID);
	CHECK_EQ(usb_comm_frame_len(&frame), 0);
	for (size_t i = 0; i < sizeof(buf); i++) {
		CHECK_EQ(buf[i], 0xAA);
	}

	CHECK_EQ(usb_comm_frame_push(&frame, chunk, sizeof(chunk)), USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_push(&frame, NULL, 0), USB_COMM_FRAME_INVALID);
	CHECK_EQ(usb_comm_frame_len(&frame), 2);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "ab", 2), 0);

	CHECK_EQ(usb_comm_frame_push(&frame, padded, sizeof(padded)), USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 3);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "ab!", 3), 0);
}

static void test_complete_then_fresh_accumulation(void)
{
	uint8_t buf[16];
	struct usb_comm_frame frame;
	const uint8_t msg1[] = { 2, 'h', 'i', 0 };
	const uint8_t invalid[] = { 9, 0, 0 };
	const uint8_t partial[] = { 1, 'Z' };
	const uint8_t final[] = { 1, '!', 0 };

	usb_comm_frame_init(&frame, buf, sizeof(buf));
	CHECK_EQ(usb_comm_frame_push(&frame, msg1, sizeof(msg1)), USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 2);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "hi", 2), 0);

	/* Re-reading after completion keeps the completed message visible. */
	CHECK_EQ(usb_comm_frame_len(&frame), 2);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "hi", 2), 0);

	/* An invalid packet does not disturb the completed message. */
	CHECK_EQ(usb_comm_frame_push(&frame, invalid, sizeof(invalid)),
		 USB_COMM_FRAME_INVALID);
	CHECK_EQ(usb_comm_frame_len(&frame), 2);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "hi", 2), 0);

	/* Next packet starts a fresh message: no leftover bytes. */
	CHECK_EQ(usb_comm_frame_push(&frame, partial, sizeof(partial)), USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_len(&frame), 1);
	CHECK_EQ(usb_comm_frame_data(&frame)[0], 'Z');

	CHECK_EQ(usb_comm_frame_push(&frame, final, sizeof(final)), USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_len(&frame), 2);
	CHECK_EQ(memcmp(usb_comm_frame_data(&frame), "Z!", 2), 0);
}

static void test_independent_instances(void)
{
	uint8_t buf_a[6];
	uint8_t buf_b[32];
	struct usb_comm_frame a;
	struct usb_comm_frame b;
	const uint8_t a_part[] = { 2, 'A', 'A' };
	const uint8_t b_part[] = { 3, 'B', 'B', 'B' };
	const uint8_t a_end[] = { 1, '!', 0 };
	const uint8_t b_end[] = { 1, '?', 0 };
	const uint8_t a_overflow[] = { 0xFF, 1, 2, 3, 4, 5, 6 };

	usb_comm_frame_init(&a, buf_a, sizeof(buf_a));
	usb_comm_frame_init(&b, buf_b, sizeof(buf_b));

	CHECK_EQ(usb_comm_frame_push(&a, a_part, sizeof(a_part)), USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_push(&b, b_part, sizeof(b_part)), USB_COMM_FRAME_MORE);
	CHECK_EQ(usb_comm_frame_push(&a, a_end, sizeof(a_end)), USB_COMM_FRAME_COMPLETE);
	CHECK_EQ(usb_comm_frame_push(&b, b_end, sizeof(b_end)), USB_COMM_FRAME_COMPLETE);

	CHECK_EQ(usb_comm_frame_len(&a), 3);
	CHECK_EQ(memcmp(usb_comm_frame_data(&a), "AA!", 3), 0);
	CHECK_EQ(usb_comm_frame_len(&b), 4);
	CHECK_EQ(memcmp(usb_comm_frame_data(&b), "BBB?", 4), 0);

	CHECK_EQ(usb_comm_frame_push(&a, a_overflow, sizeof(a_overflow)),
		 USB_COMM_FRAME_OVERFLOW);
	CHECK_EQ(usb_comm_frame_len(&a), 0);
	CHECK_EQ(usb_comm_frame_len(&b), 4);
	CHECK_EQ(memcmp(usb_comm_frame_data(&b), "BBB?", 4), 0);
}

int main(void)
{
	test_single_packet_and_fresh_message();
	test_multi_packet_reassembly();
	test_boundary_and_zero_length_chunk();
	test_invalid_header_preserves_state();
	test_overflow_and_boundary();
	test_empty_packet_invalid();
	test_complete_then_fresh_accumulation();
	test_independent_instances();

	TEST_RETURN();
}
