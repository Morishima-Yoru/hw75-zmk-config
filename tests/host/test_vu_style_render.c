/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/vu_style_render.h>

#include <errno.h>

#include "test.h"

static uint8_t fb[APP_VU_STYLE_BUFFER_SIZE];

static void fb_reset(void)
{
	memset(fb, 0, sizeof(fb));
}

static int px(int x, int y)
{
	if (x < 0 || x >= APP_VU_STYLE_WIDTH || y < 0 || y >= APP_VU_STYLE_HEIGHT) {
		return -1;
	}
	return (fb[y * APP_VU_STYLE_STRIDE + (x >> 3)] >> (7 - (x & 7))) & 1;
}

static int fb_count(void)
{
	int n = 0;

	for (int y = 0; y < APP_VU_STYLE_HEIGHT; y++) {
		for (int x = 0; x < APP_VU_STYLE_WIDTH; x++) {
			n += px(x, y);
		}
	}
	return n;
}

static void run_render(const uint8_t *program, size_t len, float heat, float peak)
{
	fb_reset();
	vu_style_render_program(fb, program, len, heat, peak);
}

static void test_validate_rejects_invalid(void)
{
	uint8_t rect[5] = { 0x01, 0, 0, 0, 0 };

	CHECK_EQ(vu_style_program_validate(NULL, 5), -EINVAL);
	CHECK_EQ(vu_style_program_validate(NULL, 0), -EINVAL);
	CHECK_EQ(vu_style_program_validate(rect, 0), -EINVAL);
	CHECK_EQ(vu_style_program_validate(rect, 4), -EINVAL);
	CHECK_EQ(vu_style_program_validate(rect, 5), 0);

	uint8_t bad_op_zero[5] = { 0x00, 0, 0, 0, 0 };

	CHECK_EQ(vu_style_program_validate(bad_op_zero, 5), -EINVAL);

	uint8_t bad_op_max[5] = { 0xFF, 0, 0, 0, 0 };

	CHECK_EQ(vu_style_program_validate(bad_op_max, 5), -EINVAL);

	uint8_t truncated_ghost[5] = { 0x04, 0, 0, 0, 0 };

	CHECK_EQ(vu_style_program_validate(truncated_ghost, 5), -EINVAL);

	uint8_t truncated_seg[6] = { 0x05, 0, 0, 0, 0, 0 };

	CHECK_EQ(vu_style_program_validate(truncated_seg, 6), -EINVAL);

	uint8_t truncated_peak[5] = { 0x06, 0, 0, 0, 0 };

	CHECK_EQ(vu_style_program_validate(truncated_peak, 5), -EINVAL);

	uint8_t truncated_chev[7] = { 0x07, 0, 0, 0, 0, 0, 0 };

	CHECK_EQ(vu_style_program_validate(truncated_chev, 7), -EINVAL);
}

static void test_validate_accepts_each_opcode(void)
{
	uint8_t rect_fill[5] = { 0x01, 8, 0, 1, 98 };
	uint8_t rect_frame[5] = { 0x02, 0, 0, 4, 4 };
	uint8_t heat_fill[5] = { 0x03, 0, 0, 4, 4 };
	uint8_t ghost_band[6] = { 0x04, 0, 0, 4, 4, 1 };
	uint8_t segments[7] = { 0x05, 10, 0, 20, 8, 2, 10 };
	uint8_t peak_bar[6] = { 0x06, 10, 0, 20, 98, 2 };
	uint8_t chevron[8] = { 0x07, 2, 49, 10, 0, 20, 30, 1 };

	CHECK_EQ(vu_style_program_validate(rect_fill, sizeof(rect_fill)), 0);
	CHECK_EQ(vu_style_program_validate(rect_frame, sizeof(rect_frame)), 0);
	CHECK_EQ(vu_style_program_validate(heat_fill, sizeof(heat_fill)), 0);
	CHECK_EQ(vu_style_program_validate(ghost_band, sizeof(ghost_band)), 0);
	CHECK_EQ(vu_style_program_validate(segments, sizeof(segments)), 0);
	CHECK_EQ(vu_style_program_validate(peak_bar, sizeof(peak_bar)), 0);
	CHECK_EQ(vu_style_program_validate(chevron, sizeof(chevron)), 0);
}

static void test_validate_size_bounds(void)
{
	uint8_t max_prog[APP_VU_STYLE_MAX_PROGRAM_SIZE] = { 0 };
	uint8_t over_prog[APP_VU_STYLE_MAX_PROGRAM_SIZE + 1] = { 0 };

	/* 32 RECT_FILL instructions fill the maximum 160 bytes exactly. */
	for (size_t i = 0; i < APP_VU_STYLE_MAX_PROGRAM_SIZE; i += 5) {
		max_prog[i] = 0x01;
	}
	CHECK_EQ(vu_style_program_validate(max_prog, APP_VU_STYLE_MAX_PROGRAM_SIZE), 0);
	CHECK_EQ(vu_style_program_validate(max_prog, APP_VU_STYLE_MAX_PROGRAM_SIZE - 1), -EINVAL);

	/* 31 RECT_FILL (155) + 1 GHOST_BAND (6) = 161 valid bytes, over limit. */
	memcpy(over_prog, max_prog, sizeof(max_prog));
	memset(&over_prog[155], 0, 6);
	over_prog[155] = 0x04;
	over_prog[160] = 1;
	CHECK_EQ(vu_style_program_validate(over_prog, APP_VU_STYLE_MAX_PROGRAM_SIZE + 1), -EINVAL);
}

static void test_validate_multiple_instructions(void)
{
	uint8_t prog[] = {
		0x01, 8,  0,  1,  98,
		0x05, 10, 0,  20, 8, 2, 10,
		0x07, 2,  49, 10, 0, 20, 30, 1,
		0x06, 10, 0,  20, 98, 2,
	};

	CHECK_EQ(sizeof(prog), 26);
	CHECK_EQ(vu_style_program_validate(prog, sizeof(prog)), 0);
	CHECK_EQ(vu_style_program_validate(prog, sizeof(prog) - 1), -EINVAL);
}

static const uint8_t expected_default[] = {
	0x01, 8,  0,  1,  98,
	0x01, 0,  96, 8,  2,
	0x01, 4,  89, 4,  1,
	0x01, 4,  79, 4,  1,
	0x01, 4,  69, 4,  1,
	0x01, 4,  59, 4,  1,
	0x01, 0,  48, 8,  2,
	0x01, 4,  39, 4,  1,
	0x01, 4,  29, 4,  1,
	0x01, 4,  19, 4,  1,
	0x01, 4,  9,  4,  1,
	0x01, 0,  0,  8,  2,
	0x05, 10, 0,  20, 8, 2, 10,
	0x06, 10, 0,  20, 98, 2,
};

static void test_default_program(void)
{
	size_t len = 0;
	const uint8_t *prog = vu_style_render_default_program(&len);

	CHECK(prog != NULL);
	CHECK_EQ(len, sizeof(expected_default));
	CHECK_EQ(sizeof(expected_default), 73);
	CHECK_EQ(memcmp(prog, expected_default, sizeof(expected_default)), 0);
	CHECK_EQ(vu_style_program_validate(prog, len), 0);
	CHECK(vu_style_render_default_program(NULL) == prog);
}

static void test_rect_fill(void)
{
	const uint8_t prog[] = { 0x01, 2, 3, 3, 2 };

	run_render(prog, sizeof(prog), 0.0f, 0.0f);
	CHECK_EQ(px(2, 3), 1);
	CHECK_EQ(px(3, 3), 1);
	CHECK_EQ(px(4, 3), 1);
	CHECK_EQ(px(2, 4), 1);
	CHECK_EQ(px(3, 4), 1);
	CHECK_EQ(px(4, 4), 1);
	CHECK_EQ(px(1, 3), 0);
	CHECK_EQ(px(5, 3), 0);
	CHECK_EQ(px(2, 2), 0);
	CHECK_EQ(px(3, 2), 0);
	CHECK_EQ(px(2, 5), 0);
	CHECK_EQ(px(3, 5), 0);
	CHECK_EQ(fb_count(), 6);
	/* MSB-first packing: x=2..4 in row 3 sets bits 5..3 of the first byte. */
	CHECK_EQ(fb[3 * APP_VU_STYLE_STRIDE], 0x38);
	CHECK_EQ(fb[4 * APP_VU_STYLE_STRIDE], 0x38);
	CHECK_EQ(fb[2 * APP_VU_STYLE_STRIDE], 0x00);
}

static void test_rect_fill_clipping(void)
{
	const uint8_t full[] = { 0x01, 0, 0, 255, 255 };
	const uint8_t corner[] = { 0x01, 28, 95, 10, 10 };
	const uint8_t off[] = { 0x01, 250, 250, 10, 10 };
	const uint8_t zero_w[] = { 0x01, 1, 1, 0, 5 };
	const uint8_t zero_h[] = { 0x01, 1, 1, 5, 0 };

	run_render(full, sizeof(full), 0.0f, 0.0f);
	CHECK_EQ(fb_count(), APP_VU_STYLE_WIDTH * APP_VU_STYLE_HEIGHT);
	CHECK_EQ(fb[0], 0xFF);
	CHECK_EQ(fb[APP_VU_STYLE_BUFFER_SIZE - 1], 0xFF);

	run_render(corner, sizeof(corner), 0.0f, 0.0f);
	CHECK_EQ(px(28, 95), 1);
	CHECK_EQ(px(31, 97), 1);
	CHECK_EQ(px(27, 95), 0);
	CHECK_EQ(px(28, 94), 0);
	CHECK_EQ(fb_count(), 4 * 3);

	run_render(off, sizeof(off), 0.0f, 0.0f);
	CHECK_EQ(fb_count(), 0);

	run_render(zero_w, sizeof(zero_w), 0.0f, 0.0f);
	CHECK_EQ(fb_count(), 0);
	run_render(zero_h, sizeof(zero_h), 0.0f, 0.0f);
	CHECK_EQ(fb_count(), 0);
}

static void test_rect_frame(void)
{
	const uint8_t prog[] = { 0x02, 2, 3, 4, 5 };
	const uint8_t zero_w[] = { 0x02, 1, 1, 0, 4 };
	const uint8_t zero_h[] = { 0x02, 1, 1, 4, 0 };
	const uint8_t one_w[] = { 0x02, 5, 5, 1, 3 };
	const uint8_t one_h[] = { 0x02, 5, 5, 3, 1 };

	run_render(prog, sizeof(prog), 0.0f, 0.0f);
	CHECK_EQ(px(2, 3), 1);
	CHECK_EQ(px(5, 3), 1);
	CHECK_EQ(px(2, 7), 1);
	CHECK_EQ(px(5, 7), 1);
	CHECK_EQ(px(3, 3), 1);
	CHECK_EQ(px(2, 5), 1);
	CHECK_EQ(px(5, 5), 1);
	CHECK_EQ(px(3, 4), 0);
	CHECK_EQ(px(4, 4), 0);
	CHECK_EQ(px(3, 6), 0);
	CHECK_EQ(px(4, 6), 0);
	CHECK_EQ(px(1, 3), 0);
	CHECK_EQ(px(2, 2), 0);
	CHECK_EQ(px(6, 3), 0);
	CHECK_EQ(px(2, 8), 0);
	CHECK_EQ(fb_count(), 14);

	run_render(zero_w, sizeof(zero_w), 0.0f, 0.0f);
	CHECK_EQ(fb_count(), 0);
	run_render(zero_h, sizeof(zero_h), 0.0f, 0.0f);
	CHECK_EQ(fb_count(), 0);

	run_render(one_w, sizeof(one_w), 0.0f, 0.0f);
	CHECK_EQ(fb_count(), 3);
	CHECK_EQ(px(5, 5), 1);
	CHECK_EQ(px(5, 6), 1);
	CHECK_EQ(px(5, 7), 1);

	run_render(one_h, sizeof(one_h), 0.0f, 0.0f);
	CHECK_EQ(fb_count(), 3);
	CHECK_EQ(px(5, 5), 1);
	CHECK_EQ(px(6, 5), 1);
	CHECK_EQ(px(7, 5), 1);
	CHECK_EQ(px(6, 6), 0);
}

static void test_heat_fill(void)
{
	const uint8_t prog[] = { 0x03, 4, 10, 3, 10 };
	const uint8_t thin[] = { 0x03, 0, 20, 2, 3 };

	run_render(prog, sizeof(prog), 0.0f, 0.0f);
	CHECK_EQ(fb_count(), 0);

	run_render(prog, sizeof(prog), 50.0f, 0.0f);
	CHECK_EQ(px(4, 14), 0);
	CHECK_EQ(px(4, 15), 1);
	CHECK_EQ(px(6, 15), 1);
	CHECK_EQ(px(4, 19), 1);
	CHECK_EQ(px(6, 19), 1);
	CHECK_EQ(px(3, 15), 0);
	CHECK_EQ(px(7, 15), 0);
	CHECK_EQ(fb_count(), 3 * 5);

	run_render(prog, sizeof(prog), 100.0f, 0.0f);
	CHECK_EQ(fb_count(), 3 * 10);
	CHECK_EQ(px(4, 10), 1);
	CHECK_EQ(px(4, 19), 1);

	/* Out-of-range heat clamps to 0 or 100. */
	run_render(prog, sizeof(prog), -25.0f, 0.0f);
	CHECK_EQ(fb_count(), 0);
	run_render(prog, sizeof(prog), 150.0f, 0.0f);
	CHECK_EQ(fb_count(), 30);

	/* Rounding: floor(pct * h / 100 + 0.5). */
	run_render(thin, sizeof(thin), 50.0f, 0.0f);
	CHECK_EQ(px(0, 20), 0);
	CHECK_EQ(px(0, 21), 1);
	CHECK_EQ(px(1, 22), 1);
	CHECK_EQ(fb_count(), 4);

	run_render(thin, sizeof(thin), 40.0f, 0.0f);
	CHECK_EQ(px(0, 21), 0);
	CHECK_EQ(px(0, 22), 1);
	CHECK_EQ(fb_count(), 2);

	run_render(thin, sizeof(thin), 10.0f, 0.0f);
	CHECK_EQ(fb_count(), 0);
}

static void test_ghost_band(void)
{
	const uint8_t horiz[] = { 0x04, 2, 10, 4, 10, 1 };
	const uint8_t diag3[] = { 0x04, 0, 20, 6, 6, 0 };

	/* h=10: heat 50 -> fill_top=15, peak 100 -> peak_top=10. */
	run_render(horiz, sizeof(horiz), 50.0f, 100.0f);
	CHECK_EQ(px(2, 9), 0);
	CHECK_EQ(px(2, 10), 1);
	CHECK_EQ(px(5, 10), 1);
	CHECK_EQ(px(2, 11), 0);
	CHECK_EQ(px(2, 12), 1);
	CHECK_EQ(px(2, 13), 0);
	CHECK_EQ(px(2, 14), 1);
	CHECK_EQ(px(2, 15), 0);
	CHECK_EQ(px(1, 10), 0);
	CHECK_EQ(px(6, 10), 0);
	CHECK_EQ(fb_count(), 12);

	/* Rows 20..25, DIAG3 hits when (x + y) % 3 == 0. */
	run_render(diag3, sizeof(diag3), 0.0f, 100.0f);
	CHECK_EQ(px(1, 20), 1);
	CHECK_EQ(px(4, 20), 1);
	CHECK_EQ(px(0, 20), 0);
	CHECK_EQ(px(2, 20), 0);
	CHECK_EQ(px(3, 20), 0);
	CHECK_EQ(px(5, 20), 0);
	CHECK_EQ(px(0, 21), 1);
	CHECK_EQ(px(1, 21), 0);
	CHECK_EQ(px(3, 21), 1);
	CHECK_EQ(px(2, 22), 1);
	CHECK_EQ(px(5, 22), 1);
	CHECK_EQ(px(0, 23), 0);
	CHECK_EQ(px(1, 23), 1);
	CHECK_EQ(px(0, 24), 1);
	CHECK_EQ(px(1, 24), 0);
	CHECK_EQ(px(3, 24), 1);
	CHECK_EQ(px(0, 25), 0);
	CHECK_EQ(px(2, 25), 1);
	CHECK_EQ(fb_count(), 12);

	/* peak below heat collapses the band. */
	run_render(horiz, sizeof(horiz), 80.0f, 40.0f);
	CHECK_EQ(fb_count(), 0);

	run_render(horiz, sizeof(horiz), 50.0f, 50.0f);
	CHECK_EQ(fb_count(), 0);

	/* Out-of-range heat/peak clamp to 0/100. */
	run_render(horiz, sizeof(horiz), -10.0f, 150.0f);
	CHECK_EQ(px(2, 10), 1);
	CHECK_EQ(px(2, 18), 1);
	CHECK_EQ(px(2, 19), 0);
	CHECK_EQ(fb_count(), 20);
}

static void test_segments(void)
{
	const uint8_t prog[] = { 0x05, 2, 10, 4, 3, 1, 4 };
	const uint8_t empty[] = { 0x05, 2, 10, 4, 3, 1, 0 };

	run_render(empty, sizeof(empty), 100.0f, 0.0f);
	CHECK_EQ(fb_count(), 0);

	/* 4 segments at y=10,14,18,22; 50% lights the bottom two. */
	run_render(prog, sizeof(prog), 50.0f, 0.0f);
	CHECK_EQ(px(2, 22), 1);
	CHECK_EQ(px(3, 23), 1);
	CHECK_EQ(px(5, 24), 1);
	CHECK_EQ(px(2, 18), 1);
	CHECK_EQ(px(3, 19), 1);
	CHECK_EQ(px(2, 14), 1);
	CHECK_EQ(px(5, 14), 1);
	CHECK_EQ(px(2, 16), 1);
	CHECK_EQ(px(5, 16), 1);
	CHECK_EQ(px(2, 15), 1);
	CHECK_EQ(px(5, 15), 1);
	CHECK_EQ(px(3, 15), 0);
	CHECK_EQ(px(4, 15), 0);
	CHECK_EQ(px(3, 14), 1);
	CHECK_EQ(px(2, 10), 1);
	CHECK_EQ(px(3, 10), 1);
	CHECK_EQ(px(3, 11), 0);
	CHECK_EQ(px(3, 12), 1);
	CHECK_EQ(px(5, 12), 1);
	CHECK_EQ(px(2, 21), 0);
	CHECK_EQ(px(2, 17), 0);
	CHECK_EQ(px(2, 13), 0);
	CHECK_EQ(px(2, 25), 0);
	CHECK_EQ(px(2, 9), 0);
	CHECK_EQ(fb_count(), 44);

	/* Truncation: 49 / 25 = 1.96 -> one segment lit. */
	run_render(prog, sizeof(prog), 49.0f, 0.0f);
	CHECK_EQ(px(3, 23), 1);
	CHECK_EQ(px(2, 18), 1);
	CHECK_EQ(px(3, 19), 0);
	CHECK_EQ(px(3, 15), 0);

	/* 24 / 25 = 0.96 -> no segment lit. */
	run_render(prog, sizeof(prog), 24.0f, 0.0f);
	CHECK_EQ(px(3, 23), 0);
	CHECK_EQ(px(2, 22), 1);
	CHECK_EQ(px(3, 19), 0);

	/* 99 / 25 = 3.96 -> three segments lit. */
	run_render(prog, sizeof(prog), 99.0f, 0.0f);
	CHECK_EQ(px(3, 15), 1);
	CHECK_EQ(px(3, 11), 0);
	CHECK_EQ(px(2, 10), 1);

	/* Heat clamps to 0..100. */
	run_render(prog, sizeof(prog), 150.0f, 0.0f);
	CHECK_EQ(px(3, 11), 1);
	run_render(prog, sizeof(prog), -10.0f, 0.0f);
	CHECK_EQ(px(3, 23), 0);
	CHECK_EQ(px(2, 22), 1);
}

static void test_peak_bar(void)
{
	const uint8_t prog[] = { 0x06, 5, 10, 3, 20, 2 };
	const uint8_t thick[] = { 0x06, 1, 5, 2, 2, 5 };
	const uint8_t no_thick[] = { 0x06, 1, 5, 2, 10, 0 };

	run_render(prog, sizeof(prog), 0.0f, 0.0f);
	CHECK_EQ(fb_count(), 0);
	run_render(prog, sizeof(prog), 0.0f, 0.4f);
	CHECK_EQ(fb_count(), 0);

	/* peak 50: travel=18, offset=9, top=19, rows 19..20. */
	run_render(prog, sizeof(prog), 0.0f, 50.0f);
	CHECK_EQ(px(5, 19), 1);
	CHECK_EQ(px(7, 19), 1);
	CHECK_EQ(px(5, 20), 1);
	CHECK_EQ(px(7, 20), 1);
	CHECK_EQ(px(5, 18), 0);
	CHECK_EQ(px(5, 21), 0);
	CHECK_EQ(px(4, 19), 0);
	CHECK_EQ(px(8, 19), 0);
	CHECK_EQ(fb_count(), 6);

	/* peak 100: top = y = 10. */
	run_render(prog, sizeof(prog), 0.0f, 100.0f);
	CHECK_EQ(px(5, 10), 1);
	CHECK_EQ(px(7, 11), 1);
	CHECK_EQ(px(5, 12), 0);

	/* Tiny peak rounds the travel offset to 0: bottom aligned. */
	run_render(prog, sizeof(prog), 0.0f, 0.5f);
	CHECK_EQ(px(5, 28), 1);
	CHECK_EQ(px(5, 29), 1);
	CHECK_EQ(px(5, 27), 0);
	CHECK_EQ(fb_count(), 6);

	/* thickness > height: travel clamps to 0, bar drawn from y. */
	run_render(thick, sizeof(thick), 0.0f, 100.0f);
	CHECK_EQ(px(1, 5), 1);
	CHECK_EQ(px(2, 9), 1);
	CHECK_EQ(px(1, 4), 0);
	CHECK_EQ(px(1, 10), 0);
	CHECK_EQ(fb_count(), 10);

	run_render(no_thick, sizeof(no_thick), 0.0f, 100.0f);
	CHECK_EQ(fb_count(), 0);
}

static void test_chevron_meter(void)
{
	/*
	 * Vertex (2,49), dx=10, dy=0, len=10, offset10=20 (d1=2.0),
	 * width10=30 (d2=5.0). Arm 0 band covers y=51..53, arm 1 y=44..46,
	 * both over x=2..11. Pixel t_min = x - 1.5 for the non-edge columns.
	 */
	const uint8_t prog[] = { 0x07, 2, 49, 10, 0, 20, 30, 1 };
	const uint8_t zero_dx[] = { 0x07, 2, 49, 0, 0, 20, 30, 1 };
	const uint8_t zero_w10[] = { 0x07, 2, 49, 10, 0, 20, 0, 1 };
	const uint8_t angled[] = { 0x07, 2, 49, 10, 4, 20, 30, 0 };

	run_render(prog, sizeof(prog), 0.0f, 0.0f);
	/* Frame arms collapse into horizontal line y=49, x=2..12. */
	CHECK_EQ(px(2, 49), 1);
	CHECK_EQ(px(7, 49), 1);
	CHECK_EQ(px(12, 49), 1);
	CHECK_EQ(px(1, 49), 0);
	CHECK_EQ(px(13, 49), 0);
	CHECK_EQ(px(7, 48), 0);
	CHECK_EQ(px(7, 50), 0);
	/* Band outline only at heat 0. */
	CHECK_EQ(px(2, 44), 1);
	CHECK_EQ(px(11, 44), 1);
	CHECK_EQ(px(7, 44), 1);
	CHECK_EQ(px(2, 46), 1);
	CHECK_EQ(px(11, 46), 1);
	CHECK_EQ(px(2, 51), 1);
	CHECK_EQ(px(11, 53), 1);
	CHECK_EQ(px(2, 45), 1);
	CHECK_EQ(px(11, 45), 1);
	CHECK_EQ(px(2, 52), 1);
	CHECK_EQ(px(11, 52), 1);
	CHECK_EQ(px(1, 45), 0);
	CHECK_EQ(px(12, 45), 0);
	/* Non-edge middle pixels stay clear. */
	CHECK_EQ(px(3, 45), 0);
	CHECK_EQ(px(10, 45), 0);
	CHECK_EQ(px(3, 52), 0);
	CHECK_EQ(px(10, 52), 0);
	/* Outside the band. */
	CHECK_EQ(px(2, 43), 0);
	CHECK_EQ(px(11, 47), 0);
	CHECK_EQ(px(2, 54), 0);
	CHECK_EQ(px(12, 44), 0);
	CHECK_EQ(px(7, 40), 0);

	/* heat 50 fills t <= 5, peak 100 ghosts t <= 10 with HORIZ (even y). */
	run_render(prog, sizeof(prog), 50.0f, 100.0f);
	CHECK_EQ(px(3, 45), 1);
	CHECK_EQ(px(6, 45), 1);
	CHECK_EQ(px(7, 45), 0);
	CHECK_EQ(px(10, 45), 0);
	CHECK_EQ(px(3, 52), 1);
	CHECK_EQ(px(7, 52), 1);
	CHECK_EQ(px(10, 52), 1);
	CHECK_EQ(px(2, 44), 1);
	CHECK_EQ(px(11, 53), 1);
	/* Peak marker at t=len: 2px wide, x=12..13, near rows 44..47/51..54. */
	CHECK_EQ(px(12, 44), 1);
	CHECK_EQ(px(13, 44), 1);
	CHECK_EQ(px(12, 47), 1);
	CHECK_EQ(px(13, 47), 1);
	CHECK_EQ(px(12, 51), 1);
	CHECK_EQ(px(12, 54), 1);
	CHECK_EQ(px(13, 54), 1);
	CHECK_EQ(px(12, 43), 0);
	CHECK_EQ(px(12, 48), 0);
	CHECK_EQ(px(12, 50), 0);
	CHECK_EQ(px(12, 55), 0);
	CHECK_EQ(px(14, 44), 0);

	/* Out-of-range clamp: heat=-20 -> 0, peak=200 -> 100. */
	run_render(prog, sizeof(prog), -20.0f, 200.0f);
	CHECK_EQ(px(3, 45), 0);
	CHECK_EQ(px(10, 45), 0);
	CHECK_EQ(px(3, 52), 1);
	CHECK_EQ(px(10, 52), 1);

	/* heat 100, peak 0: peak is raised to heat before rendering. */
	run_render(prog, sizeof(prog), 100.0f, 0.0f);
	CHECK_EQ(px(10, 45), 1);
	CHECK_EQ(px(12, 44), 1);
	CHECK_EQ(px(13, 54), 1);

	/* Out-of-range heat clamps to 100. */
	run_render(prog, sizeof(prog), 200.0f, 0.0f);
	CHECK_EQ(px(10, 45), 1);

	/* Degenerate geometry draws nothing. */
	run_render(zero_dx, sizeof(zero_dx), 50.0f, 100.0f);
	CHECK_EQ(fb_count(), 0);
	run_render(zero_w10, sizeof(zero_w10), 50.0f, 100.0f);
	CHECK_EQ(fb_count(), 0);

	/* Both frame arms drawn when dy != 0. */
	run_render(angled, sizeof(angled), 0.0f, 0.0f);
	CHECK_EQ(px(2, 49), 1);
	CHECK_EQ(px(12, 45), 1);
	CHECK_EQ(px(12, 53), 1);
	CHECK_EQ(px(20, 70), 0);
}

static void test_default_program_render(void)
{
	size_t len = 0;
	const uint8_t *prog = vu_style_render_default_program(&len);

	/* heat 0 / peak 0: left ruler plus framed segments. */
	run_render(prog, len, 0.0f, 0.0f);
	CHECK(fb_count() > 0);
	CHECK_EQ(px(8, 0), 1);
	CHECK_EQ(px(8, 50), 1);
	CHECK_EQ(px(8, 97), 1);
	CHECK_EQ(px(7, 50), 0);
	CHECK_EQ(px(9, 50), 0);
	CHECK_EQ(px(0, 0), 1);
	CHECK_EQ(px(7, 1), 1);
	CHECK_EQ(px(0, 2), 0);
	CHECK_EQ(px(4, 9), 1);
	CHECK_EQ(px(7, 9), 1);
	CHECK_EQ(px(3, 9), 0);
	CHECK_EQ(px(0, 48), 1);
	CHECK_EQ(px(7, 49), 1);
	CHECK_EQ(px(0, 50), 0);
	CHECK_EQ(px(4, 89), 1);
	CHECK_EQ(px(0, 96), 1);
	CHECK_EQ(px(7, 97), 1);
	CHECK_EQ(px(0, 95), 0);
	/* Top segment frame (y=0..7, x=10..29). */
	CHECK_EQ(px(10, 0), 1);
	CHECK_EQ(px(29, 7), 1);
	CHECK_EQ(px(11, 3), 0);
	CHECK_EQ(px(28, 6), 0);
	/* Bottom segment frame (y=90..97). */
	CHECK_EQ(px(10, 90), 1);
	CHECK_EQ(px(29, 97), 1);
	CHECK_EQ(px(11, 93), 0);
	/* Gap rows between segments. */
	CHECK_EQ(px(10, 8), 0);
	CHECK_EQ(px(10, 9), 0);

	/* peak 100 bar at heat 0 covers x=10..29, y=0..1. */
	run_render(prog, len, 0.0f, 100.0f);
	CHECK_EQ(px(15, 0), 1);
	CHECK_EQ(px(15, 1), 1);
	CHECK_EQ(px(15, 2), 0);
	CHECK_EQ(px(10, 1), 1);
	CHECK_EQ(px(29, 1), 1);
	CHECK_EQ(px(15, 8), 0);

	/* heat 100 / peak 100: all segments filled. */
	run_render(prog, len, 100.0f, 100.0f);
	CHECK_EQ(px(15, 1), 1);
	CHECK_EQ(px(15, 2), 1);
	CHECK_EQ(px(20, 15), 1);
	CHECK_EQ(px(11, 93), 1);
	CHECK_EQ(px(15, 8), 0);
	CHECK_EQ(px(15, 9), 0);
	CHECK_EQ(px(0, 50), 0);
}

static void test_unknown_opcode_stops_render(void)
{
	const uint8_t prog[] = {
		0x01, 1, 1, 1, 1,
		0x00, 0, 0, 0, 0, 0,
		0x01, 2, 2, 1, 1,
	};

	run_render(prog, sizeof(prog), 0.0f, 0.0f);
	CHECK_EQ(px(1, 1), 1);
	CHECK_EQ(px(2, 2), 0);
	CHECK_EQ(fb_count(), 1);
}

int main(void)
{
	test_validate_rejects_invalid();
	test_validate_accepts_each_opcode();
	test_validate_size_bounds();
	test_validate_multiple_instructions();
	test_default_program();
	test_rect_fill();
	test_rect_fill_clipping();
	test_rect_frame();
	test_heat_fill();
	test_ghost_band();
	test_segments();
	test_peak_bar();
	test_chevron_meter();
	test_default_program_render();
	test_unknown_opcode_stops_render();

	TEST_RETURN();
}
