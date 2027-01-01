/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/ssd16xx_window.h>

enum ssd16xx_window_result
ssd16xx_window_compute(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t pitch,
		       uint16_t panel_width, uint16_t panel_height, uint8_t scan_mode,
		       struct ssd16xx_window *out)
{
	uint16_t panel_h;
	struct ssd16xx_window window;

	if (out == NULL) {
		return SSD16XX_WINDOW_INVALID_ARGUMENT;
	}

	panel_h = panel_height - panel_height % SSD16XX_WINDOW_ROWS_PER_PAGE;

	if (pitch < width) {
		return SSD16XX_WINDOW_PITCH_TOO_SMALL;
	}

	if (pitch > width) {
		return SSD16XX_WINDOW_PITCH_UNSUPPORTED;
	}

	if ((uint32_t)y + height > panel_h) {
		return SSD16XX_WINDOW_HEIGHT_OUT_OF_BOUNDS;
	}

	if ((uint32_t)x + width > panel_width) {
		return SSD16XX_WINDOW_WIDTH_OUT_OF_BOUNDS;
	}

	if ((height % SSD16XX_WINDOW_ROWS_PER_PAGE) != 0U) {
		return SSD16XX_WINDOW_HEIGHT_NOT_ALIGNED;
	}

	if ((y % SSD16XX_WINDOW_ROWS_PER_PAGE) != 0U) {
		return SSD16XX_WINDOW_Y_NOT_ALIGNED;
	}

	/* Signed divisor keeps the driver's division behavior for zero-extent windows. */
	switch (scan_mode) {
	case SSD16XX_WINDOW_SCAN_XIYDY:
		window.x_start = (uint16_t)(y / (int)SSD16XX_WINDOW_PIXELS_PER_BYTE);
		window.x_end = (uint16_t)((y + height - 1) /
					  (int)SSD16XX_WINDOW_PIXELS_PER_BYTE);
		window.y_start = (uint16_t)(x + width - 1);
		window.y_end = x;
		break;

	case SSD16XX_WINDOW_SCAN_XDYIY:
		window.x_start = (uint16_t)((panel_h - 1 - y) /
					    (int)SSD16XX_WINDOW_PIXELS_PER_BYTE);
		window.x_end = (uint16_t)((panel_h - 1 - (y + height - 1)) /
					  (int)SSD16XX_WINDOW_PIXELS_PER_BYTE);
		window.y_start = x;
		window.y_end = (uint16_t)(x + width - 1);
		break;

	default:
		return SSD16XX_WINDOW_UNSUPPORTED_SCAN_MODE;
	}

	*out = window;
	return SSD16XX_WINDOW_OK;
}

size_t ssd16xx_window_encode_param(uint16_t value, uint8_t bits, uint8_t *data)
{
	if (data == NULL) {
		return 0;
	}

	if (bits == 8U) {
		data[0] = (uint8_t)value;
		return 1;
	}

	if (bits == 16U) {
		data[0] = (uint8_t)(value & 0xFFU);
		data[1] = (uint8_t)(value >> 8);
		return 2;
	}

	return 0;
}
