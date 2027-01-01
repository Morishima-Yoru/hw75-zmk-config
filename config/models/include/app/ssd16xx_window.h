/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#define SSD16XX_WINDOW_ROWS_PER_PAGE 8U
#define SSD16XX_WINDOW_PIXELS_PER_BYTE 8U
#define SSD16XX_WINDOW_SCAN_XIYDY 0x05U
#define SSD16XX_WINDOW_SCAN_XDYIY 0x06U

struct ssd16xx_window {
	uint16_t x_start;
	uint16_t x_end;
	uint16_t y_start;
	uint16_t y_end;
};

enum ssd16xx_window_result {
	SSD16XX_WINDOW_OK = 0,
	SSD16XX_WINDOW_PITCH_TOO_SMALL,
	SSD16XX_WINDOW_PITCH_UNSUPPORTED,
	SSD16XX_WINDOW_HEIGHT_OUT_OF_BOUNDS,
	SSD16XX_WINDOW_WIDTH_OUT_OF_BOUNDS,
	SSD16XX_WINDOW_HEIGHT_NOT_ALIGNED,
	SSD16XX_WINDOW_Y_NOT_ALIGNED,
	SSD16XX_WINDOW_UNSUPPORTED_SCAN_MODE,
	SSD16XX_WINDOW_INVALID_ARGUMENT,
};

enum ssd16xx_window_result
ssd16xx_window_compute(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t pitch,
		       uint16_t panel_width, uint16_t panel_height, uint8_t scan_mode,
		       struct ssd16xx_window *out);

/*
 * Encode an address parameter as little-endian bytes into data.
 * Returns 1 for bits == 8, 2 for bits == 16, and 0 for other bit widths or a
 * NULL data pointer (data is left untouched when returning 0).
 */
size_t ssd16xx_window_encode_param(uint16_t value, uint8_t bits, uint8_t *data);
