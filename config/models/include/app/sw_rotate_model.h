/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

struct sw_rotate_model {
	uint16_t src_width;
	uint16_t src_height;
	uint16_t dst_width;
	uint16_t dst_height;
	bool startup_hidden;
};

enum sw_rotate_init_result {
	SW_ROTATE_INIT_OK = 0,
	SW_ROTATE_INIT_WIDTH_MISMATCH,
	SW_ROTATE_INIT_HEIGHT_MISMATCH,
};

enum sw_rotate_transform_result {
	SW_ROTATE_TRANSFORM_OK = 0,
	SW_ROTATE_TRANSFORM_UNSUPPORTED = 1,
};

struct sw_rotate_write_info {
	uint16_t dst_x;
	uint16_t dst_y;
	uint16_t width;
	uint16_t height;
	uint32_t buf_size;
	bool reveal;
};

/*
 * Validate geometry and store the model.
 * A NULL model is reported as SW_ROTATE_INIT_WIDTH_MISMATCH; on any failure the
 * model is left untouched. Width is checked before height, matching the driver.
 */
enum sw_rotate_init_result
sw_rotate_model_init(struct sw_rotate_model *model, uint16_t src_width, uint16_t src_height,
		     uint16_t dst_width, uint16_t dst_height, bool startup_hidden);

bool sw_rotate_model_hidden(const struct sw_rotate_model *model);
void sw_rotate_model_reveal(struct sw_rotate_model *model);

/*
 * Rotate a MONO_VTILED byte buffer into dst and describe the resulting write.
 * Returns SW_ROTATE_TRANSFORM_UNSUPPORTED without touching dst or out when any
 * pointer is NULL, pitch != width, width is not a multiple of 8, or buf_size is
 * smaller than the rotated pixel buffer. Does not mutate the model; the caller
 * commits reveal with sw_rotate_model_reveal() after a successful write.
 */
enum sw_rotate_transform_result
sw_rotate_model_write(const struct sw_rotate_model *model, uint16_t x, uint16_t y,
		      uint16_t width, uint16_t height, uint32_t pitch, uint32_t buf_size,
		      const uint8_t *src, uint8_t *dst, struct sw_rotate_write_info *out);
