/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <app/sw_rotate_model.h>

#include "test.h"

static void test_init_ok_stores_geometry_and_hidden(void)
{
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 32, 16, 16, 32, true), SW_ROTATE_INIT_OK);
	CHECK_EQ(m.src_width, 32);
	CHECK_EQ(m.src_height, 16);
	CHECK_EQ(m.dst_width, 16);
	CHECK_EQ(m.dst_height, 32);
	CHECK_EQ(m.startup_hidden, true);
	CHECK(sw_rotate_model_hidden(&m));

	CHECK_EQ(sw_rotate_model_init(&m, 64, 24, 24, 64, false), SW_ROTATE_INIT_OK);
	CHECK_EQ(m.src_width, 64);
	CHECK_EQ(m.src_height, 24);
	CHECK_EQ(m.dst_width, 24);
	CHECK_EQ(m.dst_height, 64);
	CHECK_EQ(m.startup_hidden, false);
	CHECK(!sw_rotate_model_hidden(&m));
}

static void test_init_width_mismatch_leaves_model_untouched(void)
{
	struct sw_rotate_model m = {
		.src_width = 0x1111,
		.src_height = 0x2222,
		.dst_width = 0x3333,
		.dst_height = 0x4444,
		.startup_hidden = true,
	};
	const struct sw_rotate_model sentinel = m;

	/* src_width must equal dst_height. */
	CHECK_EQ(sw_rotate_model_init(&m, 32, 16, 16, 8, false),
		 SW_ROTATE_INIT_WIDTH_MISMATCH);
	CHECK_EQ(memcmp(&m, &sentinel, sizeof(m)), 0);
}

static void test_init_height_mismatch_leaves_model_untouched(void)
{
	struct sw_rotate_model m = {
		.src_width = 0x1111,
		.src_height = 0x2222,
		.dst_width = 0x3333,
		.dst_height = 0x4444,
		.startup_hidden = true,
	};
	const struct sw_rotate_model sentinel = m;

	/* Width matches (src_width == dst_height), src_height must equal dst_width. */
	CHECK_EQ(sw_rotate_model_init(&m, 16, 32, 8, 16, false),
		 SW_ROTATE_INIT_HEIGHT_MISMATCH);
	CHECK_EQ(memcmp(&m, &sentinel, sizeof(m)), 0);
}

static void test_init_both_mismatch_reports_width_first(void)
{
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 32, 16, 32, 16, true),
		 SW_ROTATE_INIT_WIDTH_MISMATCH);
	CHECK_EQ(m.src_width, 0);
	CHECK_EQ(m.src_height, 0);
	CHECK_EQ(m.dst_width, 0);
	CHECK_EQ(m.dst_height, 0);
	CHECK_EQ(m.startup_hidden, false);
}

static void test_init_null_model(void)
{
	CHECK_EQ(sw_rotate_model_init(NULL, 32, 16, 16, 32, true),
		 SW_ROTATE_INIT_WIDTH_MISMATCH);
}

static void test_hidden_and_reveal_accessors(void)
{
	struct sw_rotate_model m = { 0 };

	CHECK(!sw_rotate_model_hidden(NULL));

	CHECK_EQ(sw_rotate_model_init(&m, 32, 16, 16, 32, true), SW_ROTATE_INIT_OK);
	CHECK(sw_rotate_model_hidden(&m));

	sw_rotate_model_reveal(&m);
	CHECK(!sw_rotate_model_hidden(&m));

	/* Reveal is idempotent. */
	sw_rotate_model_reveal(&m);
	CHECK(!sw_rotate_model_hidden(&m));
	CHECK_EQ(m.startup_hidden, false);

	/* Reveal on a NULL model is a no-op. */
	sw_rotate_model_reveal(NULL);
}

static void test_transform_width16_height3(void)
{
	const uint8_t src[] = { 10, 11, 12, 13, 14, 15 };
	/* dx = (3 - 1) - sy, dy = sx, dst[dx + 3 * dy] = src[2 * sy + sx] */
	const uint8_t expected[] = { 14, 12, 10, 15, 13, 11 };
	uint8_t dst[sizeof(expected) + 1];
	struct sw_rotate_write_info info = { 0 };
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 16, 3, 3, 16, false), SW_ROTATE_INIT_OK);

	memset(dst, 0xAA, sizeof(dst));
	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 16, 3, 16, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(memcmp(dst, expected, sizeof(expected)), 0);
	CHECK_EQ(dst[sizeof(expected)], 0xAA);
}

static void test_transform_width32_height4(void)
{
	const uint8_t src[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
	const uint8_t expected[] = { 12, 8, 4,  0, 13, 9, 5,  1,
				     14, 10, 6, 2, 15, 11, 7, 3 };
	uint8_t dst[sizeof(expected) + 2];
	struct sw_rotate_write_info info = { 0 };
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 32, 4, 4, 32, false), SW_ROTATE_INIT_OK);

	memset(dst, 0xAA, sizeof(dst));
	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 32, 4, 32, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(memcmp(dst, expected, sizeof(expected)), 0);
	CHECK_EQ(dst[sizeof(expected)], 0xAA);
	CHECK_EQ(dst[sizeof(expected) + 1], 0xAA);
}

static void test_transform_width8_height1(void)
{
	const uint8_t src[] = { 0x42 };
	uint8_t dst[] = { 0xAA, 0xEE };
	struct sw_rotate_write_info info = { 0 };
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 8, 1, 1, 8, false), SW_ROTATE_INIT_OK);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 8, 1, 8, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(dst[0], 0x42);
	CHECK_EQ(dst[1], 0xEE);
}

static void test_transform_matches_reference_across_dimensions(void)
{
	const uint16_t widths[] = { 8, 16, 24, 32, 64 };
	const uint16_t heights[] = { 1, 2, 3, 4, 5 };

	for (size_t wi = 0; wi < sizeof(widths) / sizeof(widths[0]); wi++) {
		for (size_t hi = 0; hi < sizeof(heights) / sizeof(heights[0]); hi++) {
			const uint16_t width = widths[wi];
			const uint16_t height = heights[hi];
			const uint16_t sw = width / 8;
			const uint16_t sh = height;
			const size_t size = (size_t)sw * sh;
			uint8_t src[64 * 8];
			uint8_t dst[64 * 8 + 2];
			uint8_t expected[64 * 8];
			struct sw_rotate_write_info info = { 0 };
			struct sw_rotate_model m = { 0 };

			for (size_t i = 0; i < size; i++) {
				src[i] = (uint8_t)(i * 7 + 3);
			}
			/* Reference rotation: dx = (height - 1) - sy, dy = sx. */
			for (uint16_t sy = 0; sy < sh; sy++) {
				for (uint16_t sx = 0; sx < sw; sx++) {
					expected[((height - 1) - sy) + sh * sx] =
						src[sw * sy + sx];
				}
			}

			CHECK_EQ(sw_rotate_model_init(&m, width, height, height, width, false),
				 SW_ROTATE_INIT_OK);

			memset(dst, 0xAA, sizeof(dst));
			CHECK_EQ(sw_rotate_model_write(&m, 0, 0, width, height, width, size,
						       src, dst, &info),
				 SW_ROTATE_TRANSFORM_OK);
			CHECK_EQ(memcmp(dst, expected, size), 0);
			/* Every destination byte in range written, no overflow. */
			CHECK_EQ(dst[size], 0xAA);
			CHECK_EQ(dst[size + 1], 0xAA);
		}
	}
}

static void test_write_pitch_mismatch_unsupported(void)
{
	const uint8_t src[] = { 10, 11, 12, 13, 14, 15 };
	uint8_t dst[] = { 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xEE };
	struct sw_rotate_write_info info = {
		.dst_x = 0x1234,
		.dst_y = 0x2345,
		.width = 0x3456,
		.height = 0x4567,
		.buf_size = 0x55667788,
		.reveal = true,
	};
	const struct sw_rotate_write_info sentinel = info;
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 16, 3, 3, 16, false), SW_ROTATE_INIT_OK);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 16, 3, 8, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_UNSUPPORTED);
	CHECK_EQ(dst[0], 0xAA);
	CHECK_EQ(dst[1], 0xAA);
	CHECK_EQ(dst[2], 0xAA);
	CHECK_EQ(dst[3], 0xAA);
	CHECK_EQ(dst[4], 0xAA);
	CHECK_EQ(dst[5], 0xAA);
	CHECK_EQ(dst[6], 0xEE);
	CHECK_EQ(memcmp(&info, &sentinel, sizeof(info)), 0);
}

static void test_write_width_not_multiple_of_bits_unsupported(void)
{
	const uint8_t src[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
	uint8_t dst[8];
	struct sw_rotate_write_info info = {
		.dst_x = 0x1234,
		.dst_y = 0x2345,
		.width = 0x3456,
		.height = 0x4567,
		.buf_size = 0x55667788,
		.reveal = true,
	};
	const struct sw_rotate_write_info sentinel = info;
	struct sw_rotate_model m = { 0 };

	memset(dst, 0xAA, sizeof(dst));
	CHECK_EQ(sw_rotate_model_init(&m, 12, 2, 2, 12, false), SW_ROTATE_INIT_OK);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 12, 2, 12, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_UNSUPPORTED);
	for (size_t i = 0; i < sizeof(dst); i++) {
		CHECK_EQ(dst[i], 0xAA);
	}
	CHECK_EQ(memcmp(&info, &sentinel, sizeof(info)), 0);
}

static void test_write_buf_size_too_small_unsupported(void)
{
	const uint8_t src[] = { 10, 11, 12, 13, 14, 15 };
	const uint8_t expected[] = { 14, 12, 10, 15, 13, 11 };
	uint8_t dst[sizeof(expected)];
	struct sw_rotate_write_info info = {
		.dst_x = 0x1234,
		.dst_y = 0x2345,
		.width = 0x3456,
		.height = 0x4567,
		.buf_size = 0x55667788,
		.reveal = true,
	};
	const struct sw_rotate_write_info sentinel = info;
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 16, 3, 3, 16, false), SW_ROTATE_INIT_OK);

	memset(dst, 0xAA, sizeof(dst));
	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 16, 3, 16, sizeof(src) - 1, src, dst, &info),
		 SW_ROTATE_TRANSFORM_UNSUPPORTED);
	for (size_t i = 0; i < sizeof(dst); i++) {
		CHECK_EQ(dst[i], 0xAA);
	}
	CHECK_EQ(memcmp(&info, &sentinel, sizeof(info)), 0);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 16, 3, 16, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(memcmp(dst, expected, sizeof(expected)), 0);
}

static void test_write_null_arguments_unsupported(void)
{
	const uint8_t src[] = { 10, 11, 12, 13, 14, 15 };
	uint8_t dst[] = { 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA };
	struct sw_rotate_write_info info = {
		.dst_x = 0x1234,
		.dst_y = 0x2345,
		.width = 0x3456,
		.height = 0x4567,
		.buf_size = 0x55667788,
		.reveal = true,
	};
	const struct sw_rotate_write_info sentinel = info;
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 16, 3, 3, 16, true), SW_ROTATE_INIT_OK);

	CHECK_EQ(sw_rotate_model_write(NULL, 0, 0, 16, 3, 16, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_UNSUPPORTED);
	CHECK_EQ(memcmp(&info, &sentinel, sizeof(info)), 0);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 16, 3, 16, sizeof(src), NULL, dst, &info),
		 SW_ROTATE_TRANSFORM_UNSUPPORTED);
	CHECK_EQ(memcmp(&info, &sentinel, sizeof(info)), 0);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 16, 3, 16, sizeof(src), src, NULL, &info),
		 SW_ROTATE_TRANSFORM_UNSUPPORTED);
	CHECK_EQ(memcmp(&info, &sentinel, sizeof(info)), 0);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 16, 3, 16, sizeof(src), src, dst, NULL),
		 SW_ROTATE_TRANSFORM_UNSUPPORTED);

	for (size_t i = 0; i < sizeof(dst); i++) {
		CHECK_EQ(dst[i], 0xAA);
	}
}

static void test_write_info_descriptor_fields(void)
{
	const uint8_t src[32 * 16 / 8] = { 0 };
	uint8_t dst[32 * 16 / 8];
	struct sw_rotate_write_info info = { 0 };
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 32, 16, 16, 32, false), SW_ROTATE_INIT_OK);

	CHECK_EQ(sw_rotate_model_write(&m, 4, 0, 16, 3, 16, 0x12345678U, src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	/* Rotated descriptor: width = height_in, height = width_in. */
	CHECK_EQ(info.width, 3);
	CHECK_EQ(info.height, 16);
	CHECK_EQ(info.buf_size, 0x12345678U);
	CHECK_EQ(info.dst_x, 13);
	CHECK_EQ(info.dst_y, 4);
	CHECK_EQ(info.reveal, false);
}

static void test_write_info_dst_coordinates(void)
{
	const uint8_t src[64] = { 0 };
	uint8_t dst[64];
	struct sw_rotate_write_info info = { 0 };
	struct sw_rotate_model m = { 0 };

	/* dst_width = 32, dst_height = 8 (src 8 x 32). */
	CHECK_EQ(sw_rotate_model_init(&m, 8, 32, 32, 8, false), SW_ROTATE_INIT_OK);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 8, 8, 8, 8, src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.dst_x, 24);
	CHECK_EQ(info.dst_y, 0);

	CHECK_EQ(sw_rotate_model_write(&m, 5, 8, 8, 8, 8, 8, src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.dst_x, 16);
	CHECK_EQ(info.dst_y, 5);

	CHECK_EQ(sw_rotate_model_write(&m, 9, 24, 8, 8, 8, 8, src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.dst_x, 0);
	CHECK_EQ(info.dst_y, 9);

	/* Underflow matches the driver's 16-bit unsigned subtraction. */
	CHECK_EQ(sw_rotate_model_write(&m, 1, 30, 8, 8, 8, 8, src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.dst_x, 65530);
	CHECK_EQ(info.dst_y, 1);

	/* dst_width = 40, dst_height = 16 (src 16 x 40). */
	CHECK_EQ(sw_rotate_model_init(&m, 16, 40, 40, 16, false), SW_ROTATE_INIT_OK);

	CHECK_EQ(sw_rotate_model_write(&m, 2, 10, 16, 12, 16, 16 * 12 / 8, src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.dst_x, 18);
	CHECK_EQ(info.dst_y, 2);
	CHECK_EQ(info.width, 12);
	CHECK_EQ(info.height, 16);

	CHECK_EQ(sw_rotate_model_write(&m, 2, 28, 16, 12, 16, 16 * 12 / 8, src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.dst_x, 0);
	CHECK_EQ(info.dst_y, 2);
}

static void test_reveal_predicate_full_frame_only(void)
{
	const uint8_t src[32 * 16 / 8] = { 0 };
	uint8_t dst[32 * 16 / 8];
	struct sw_rotate_write_info info = { 0 };
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 32, 16, 16, 32, true), SW_ROTATE_INIT_OK);

	/* Full-frame write at origin while hidden reveals, but does not mutate state. */
	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 32, 16, 32, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.reveal, true);
	CHECK(sw_rotate_model_hidden(&m));

	/* Partial offsets never reveal. */
	CHECK_EQ(sw_rotate_model_write(&m, 1, 0, 32, 16, 32, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.reveal, false);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 1, 32, 16, 32, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.reveal, false);

	/* Partial sizes at origin never reveal. */
	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 16, 16, 16, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.reveal, false);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 32, 8, 32, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.reveal, false);

	/* Once revealed, no further write reports reveal. */
	sw_rotate_model_reveal(&m);
	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 32, 16, 32, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.reveal, false);
	CHECK(!sw_rotate_model_hidden(&m));
}

static void test_reveal_predicate_false_when_not_hidden(void)
{
	const uint8_t src[32 * 16 / 8] = { 0 };
	uint8_t dst[32 * 16 / 8];
	struct sw_rotate_write_info info = { 0 };
	struct sw_rotate_model m = { 0 };

	CHECK_EQ(sw_rotate_model_init(&m, 32, 16, 16, 32, false), SW_ROTATE_INIT_OK);

	CHECK_EQ(sw_rotate_model_write(&m, 0, 0, 32, 16, 32, sizeof(src), src, dst, &info),
		 SW_ROTATE_TRANSFORM_OK);
	CHECK_EQ(info.reveal, false);
	CHECK(!sw_rotate_model_hidden(&m));
}

int main(void)
{
	test_init_ok_stores_geometry_and_hidden();
	test_init_width_mismatch_leaves_model_untouched();
	test_init_height_mismatch_leaves_model_untouched();
	test_init_both_mismatch_reports_width_first();
	test_init_null_model();
	test_hidden_and_reveal_accessors();
	test_transform_width16_height3();
	test_transform_width32_height4();
	test_transform_width8_height1();
	test_transform_matches_reference_across_dimensions();
	test_write_pitch_mismatch_unsupported();
	test_write_width_not_multiple_of_bits_unsupported();
	test_write_buf_size_too_small_unsupported();
	test_write_null_arguments_unsupported();
	test_write_info_descriptor_fields();
	test_write_info_dst_coordinates();
	test_reveal_predicate_full_frame_only();
	test_reveal_predicate_false_when_not_hidden();

	TEST_RETURN();
}
