/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>
#include <string.h>

#include <app/ssd16xx_window.h>

#include "test.h"

#define SENTINEL_X_START 0x1111U
#define SENTINEL_X_END 0x2222U
#define SENTINEL_Y_START 0x3333U
#define SENTINEL_Y_END 0x4444U

static void reset_window(struct ssd16xx_window *window)
{
	window->x_start = SENTINEL_X_START;
	window->x_end = SENTINEL_X_END;
	window->y_start = SENTINEL_Y_START;
	window->y_end = SENTINEL_Y_END;
}

static void check_sentinel(const struct ssd16xx_window *window)
{
	CHECK_EQ(window->x_start, SENTINEL_X_START);
	CHECK_EQ(window->x_end, SENTINEL_X_END);
	CHECK_EQ(window->y_start, SENTINEL_Y_START);
	CHECK_EQ(window->y_end, SENTINEL_Y_END);
}

static void check_window(const struct ssd16xx_window *window, uint16_t x_start,
			 uint16_t x_end, uint16_t y_start, uint16_t y_end)
{
	CHECK_EQ(window->x_start, x_start);
	CHECK_EQ(window->x_end, x_end);
	CHECK_EQ(window->y_start, y_start);
	CHECK_EQ(window->y_end, y_end);
}

static enum ssd16xx_window_result compute(uint16_t x, uint16_t y, uint16_t width,
					  uint16_t height, uint16_t pitch,
					  uint16_t panel_width, uint16_t panel_height,
					  uint8_t scan_mode, struct ssd16xx_window *out)
{
	return ssd16xx_window_compute(x, y, width, height, pitch, panel_width,
				      panel_height, scan_mode, out);
}

static void test_constants(void)
{
	CHECK_EQ(SSD16XX_WINDOW_ROWS_PER_PAGE, 8);
	CHECK_EQ(SSD16XX_WINDOW_PIXELS_PER_BYTE, 8);
	CHECK_EQ(SSD16XX_WINDOW_SCAN_XIYDY, 0x05);
	CHECK_EQ(SSD16XX_WINDOW_SCAN_XDYIY, 0x06);
}

static void test_encode_param_8bit(void)
{
	uint8_t data[4];

	memset(data, 0xAA, sizeof(data));
	CHECK_EQ(ssd16xx_window_encode_param(0x0000, 8, data), 1);
	CHECK_EQ(data[0], 0x00);
	CHECK_EQ(data[1], 0xAA);
	CHECK_EQ(data[2], 0xAA);

	memset(data, 0xAA, sizeof(data));
	CHECK_EQ(ssd16xx_window_encode_param(0x00FF, 8, data), 1);
	CHECK_EQ(data[0], 0xFF);
	CHECK_EQ(data[1], 0xAA);

	memset(data, 0xAA, sizeof(data));
	CHECK_EQ(ssd16xx_window_encode_param(0x0100, 8, data), 1);
	CHECK_EQ(data[0], 0x00);
	CHECK_EQ(data[1], 0xAA);

	memset(data, 0xAA, sizeof(data));
	CHECK_EQ(ssd16xx_window_encode_param(0xFFFF, 8, data), 1);
	CHECK_EQ(data[0], 0xFF);
	CHECK_EQ(data[1], 0xAA);
}

static void test_encode_param_16bit(void)
{
	uint8_t data[4];

	memset(data, 0xAA, sizeof(data));
	CHECK_EQ(ssd16xx_window_encode_param(0x0000, 16, data), 2);
	CHECK_EQ(data[0], 0x00);
	CHECK_EQ(data[1], 0x00);
	CHECK_EQ(data[2], 0xAA);

	memset(data, 0xAA, sizeof(data));
	CHECK_EQ(ssd16xx_window_encode_param(0x00FF, 16, data), 2);
	CHECK_EQ(data[0], 0xFF);
	CHECK_EQ(data[1], 0x00);
	CHECK_EQ(data[2], 0xAA);

	memset(data, 0xAA, sizeof(data));
	CHECK_EQ(ssd16xx_window_encode_param(0x0100, 16, data), 2);
	CHECK_EQ(data[0], 0x00);
	CHECK_EQ(data[1], 0x01);
	CHECK_EQ(data[2], 0xAA);

	memset(data, 0xAA, sizeof(data));
	CHECK_EQ(ssd16xx_window_encode_param(0xFFFF, 16, data), 2);
	CHECK_EQ(data[0], 0xFF);
	CHECK_EQ(data[1], 0xFF);
	CHECK_EQ(data[2], 0xAA);
}

static void test_encode_param_unsupported_bits_and_null(void)
{
	static const uint8_t invalid_bits[] = { 0, 7, 9, 32 };
	uint8_t data[4];

	for (size_t i = 0; i < sizeof(invalid_bits) / sizeof(invalid_bits[0]); i++) {
		memset(data, 0xAA, sizeof(data));
		CHECK_EQ(ssd16xx_window_encode_param(0x1234, invalid_bits[i], data), 0);
		CHECK_EQ(data[0], 0xAA);
		CHECK_EQ(data[1], 0xAA);
		CHECK_EQ(data[2], 0xAA);
		CHECK_EQ(data[3], 0xAA);
	}

	CHECK_EQ(ssd16xx_window_encode_param(0x1234, 8, NULL), 0);
	CHECK_EQ(ssd16xx_window_encode_param(0x1234, 16, NULL), 0);
	CHECK_EQ(ssd16xx_window_encode_param(0x1234, 0, NULL), 0);
}

static void test_compute_validation_order(void)
{
	struct ssd16xx_window window;

	/* pitch < width wins over every other failing condition. */
	reset_window(&window);
	CHECK_EQ(compute(200, 200, 8, 3, 7, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_PITCH_TOO_SMALL);
	check_sentinel(&window);

	/* pitch > width wins over bounds and alignment failures. */
	reset_window(&window);
	CHECK_EQ(compute(200, 200, 8, 3, 9, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_PITCH_UNSUPPORTED);
	check_sentinel(&window);

	/* height bounds checked before width bounds and alignment. */
	reset_window(&window);
	CHECK_EQ(compute(200, 200, 3, 3, 3, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_OUT_OF_BOUNDS);
	check_sentinel(&window);

	/* width bounds checked before height/y alignment. */
	reset_window(&window);
	CHECK_EQ(compute(15, 4, 3, 4, 3, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_WIDTH_OUT_OF_BOUNDS);
	check_sentinel(&window);

	/* alignment checked after both bounds. */
	reset_window(&window);
	CHECK_EQ(compute(0, 17, 8, 4, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_OUT_OF_BOUNDS);
	check_sentinel(&window);

	reset_window(&window);
	CHECK_EQ(compute(9, 0, 8, 4, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_WIDTH_OUT_OF_BOUNDS);
	check_sentinel(&window);

	/* height alignment checked before y alignment. */
	reset_window(&window);
	CHECK_EQ(compute(0, 4, 8, 4, 8, 16, 16, 99, &window),
		 SSD16XX_WINDOW_HEIGHT_NOT_ALIGNED);
	check_sentinel(&window);

	/* y alignment checked before scan mode. */
	reset_window(&window);
	CHECK_EQ(compute(0, 4, 8, 8, 8, 16, 16, 99, &window),
		 SSD16XX_WINDOW_Y_NOT_ALIGNED);
	check_sentinel(&window);
}

static void test_compute_alignment_and_bounds_acceptance(void)
{
	struct ssd16xx_window window;

	/* y + height == panel_h and x + width == panel_width are accepted. */
	CHECK_EQ(compute(8, 8, 8, 8, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 1, 1, 15, 8);

	CHECK_EQ(compute(0, 0, 16, 16, 16, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 0, 1, 15, 0);

	/* One past the boundary fails. */
	CHECK_EQ(compute(0, 17, 8, 8, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_OUT_OF_BOUNDS);
	CHECK_EQ(compute(9, 0, 8, 8, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_WIDTH_OUT_OF_BOUNDS);
	CHECK_EQ(compute(0, 9, 8, 8, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_OUT_OF_BOUNDS);

	/* Height values that are not multiples of 8. */
	CHECK_EQ(compute(0, 0, 8, 1, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_NOT_ALIGNED);
	CHECK_EQ(compute(0, 0, 8, 4, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_NOT_ALIGNED);
	CHECK_EQ(compute(0, 0, 8, 9, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_NOT_ALIGNED);
	CHECK_EQ(compute(0, 0, 8, 15, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_NOT_ALIGNED);

	/* Y values that are not multiples of 8. */
	CHECK_EQ(compute(0, 1, 8, 8, 8, 16, 32, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_Y_NOT_ALIGNED);
	CHECK_EQ(compute(0, 7, 8, 8, 8, 16, 32, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_Y_NOT_ALIGNED);
	CHECK_EQ(compute(0, 9, 8, 8, 8, 16, 32, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_Y_NOT_ALIGNED);
	CHECK_EQ(compute(0, 15, 8, 8, 8, 16, 32, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_Y_NOT_ALIGNED);
}

static void test_compute_panel_height_truncation(void)
{
	struct ssd16xx_window window;

	/* panel_height 20 truncates panel_h to 16. */
	CHECK_EQ(compute(0, 8, 8, 8, 8, 16, 20, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 1, 1, 7, 0);

	CHECK_EQ(compute(0, 16, 8, 8, 8, 16, 20, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_OUT_OF_BOUNDS);

	/* panel_height 7 truncates panel_h to 0. */
	CHECK_EQ(compute(0, 0, 8, 8, 8, 16, 7, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_OUT_OF_BOUNDS);

	/* Truncated panel_h feeds the XDYIY x address math: panel_h = 16. */
	CHECK_EQ(compute(0, 0, 8, 8, 8, 16, 20, SSD16XX_WINDOW_SCAN_XDYIY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 1, 1, 0, 7);
}

static void test_compute_xiydy_windows(void)
{
	struct ssd16xx_window window;

	CHECK_EQ(compute(0, 0, 8, 8, 8, 200, 200, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 0, 0, 7, 0);

	CHECK_EQ(compute(16, 8, 16, 16, 16, 200, 200, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 1, 2, 31, 16);

	CHECK_EQ(compute(5, 24, 10, 32, 10, 200, 200, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 3, 6, 14, 5);

	CHECK_EQ(compute(0, 0, 200, 200, 200, 200, 200, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 0, 24, 199, 0);

	/* Zero extents preserve the driver's signed-before-truncation math. */
	CHECK_EQ(compute(0, 0, 0, 0, 0, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 0, 0, 0xFFFFU, 0);
}

static void test_compute_xdyiy_windows(void)
{
	struct ssd16xx_window window;

	CHECK_EQ(compute(0, 0, 8, 8, 8, 200, 200, SSD16XX_WINDOW_SCAN_XDYIY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 24, 24, 0, 7);

	CHECK_EQ(compute(16, 8, 16, 16, 16, 200, 200, SSD16XX_WINDOW_SCAN_XDYIY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 23, 22, 16, 31);

	CHECK_EQ(compute(5, 24, 10, 32, 10, 200, 200, SSD16XX_WINDOW_SCAN_XDYIY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 21, 18, 5, 14);

	CHECK_EQ(compute(0, 0, 200, 200, 200, 200, 200, SSD16XX_WINDOW_SCAN_XDYIY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 24, 0, 0, 199);

	/* Zero extents preserve the driver's signed-before-truncation math. */
	CHECK_EQ(compute(0, 0, 0, 0, 0, 16, 16, SSD16XX_WINDOW_SCAN_XDYIY, &window),
		 SSD16XX_WINDOW_OK);
	check_window(&window, 1, 2, 0, 0xFFFFU);
}

static void test_compute_unsupported_scan_mode(void)
{
	static const uint8_t scan_modes[] = { 0x00, 0x01, 0x04, 0x07, 0xFF };
	struct ssd16xx_window window;

	for (size_t i = 0; i < sizeof(scan_modes) / sizeof(scan_modes[0]); i++) {
		reset_window(&window);
		CHECK_EQ(compute(0, 0, 8, 8, 8, 16, 16, scan_modes[i], &window),
			 SSD16XX_WINDOW_UNSUPPORTED_SCAN_MODE);
		check_sentinel(&window);
	}
}

static void test_compute_null_output(void)
{
	CHECK_EQ(compute(0, 0, 8, 8, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, NULL),
		 SSD16XX_WINDOW_INVALID_ARGUMENT);
	CHECK_EQ(compute(0, 0, 8, 8, 8, 16, 16, SSD16XX_WINDOW_SCAN_XDYIY, NULL),
		 SSD16XX_WINDOW_INVALID_ARGUMENT);
	CHECK_EQ(compute(0, 0, 8, 8, 7, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, NULL),
		 SSD16XX_WINDOW_INVALID_ARGUMENT);
}

static void test_compute_failure_leaves_sentinel_untouched(void)
{
	struct ssd16xx_window window;

	reset_window(&window);
	CHECK_EQ(compute(200, 200, 8, 8, 7, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_PITCH_TOO_SMALL);
	check_sentinel(&window);

	reset_window(&window);
	CHECK_EQ(compute(200, 200, 8, 8, 9, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_PITCH_UNSUPPORTED);
	check_sentinel(&window);

	reset_window(&window);
	CHECK_EQ(compute(0, 200, 8, 8, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_OUT_OF_BOUNDS);
	check_sentinel(&window);

	reset_window(&window);
	CHECK_EQ(compute(200, 0, 8, 8, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_WIDTH_OUT_OF_BOUNDS);
	check_sentinel(&window);

	reset_window(&window);
	CHECK_EQ(compute(0, 0, 8, 4, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_HEIGHT_NOT_ALIGNED);
	check_sentinel(&window);

	reset_window(&window);
	CHECK_EQ(compute(0, 4, 8, 8, 8, 16, 16, SSD16XX_WINDOW_SCAN_XIYDY, &window),
		 SSD16XX_WINDOW_Y_NOT_ALIGNED);
	check_sentinel(&window);

	reset_window(&window);
	CHECK_EQ(compute(0, 0, 8, 8, 8, 16, 16, 0x00, &window),
		 SSD16XX_WINDOW_UNSUPPORTED_SCAN_MODE);
	check_sentinel(&window);
}

int main(void)
{
	test_constants();
	test_encode_param_8bit();
	test_encode_param_16bit();
	test_encode_param_unsupported_bits_and_null();
	test_compute_validation_order();
	test_compute_alignment_and_bounds_acceptance();
	test_compute_panel_height_truncation();
	test_compute_xiydy_windows();
	test_compute_xdyiy_windows();
	test_compute_unsupported_scan_mode();
	test_compute_null_output();
	test_compute_failure_leaves_sentinel_untouched();

	TEST_RETURN();
}
