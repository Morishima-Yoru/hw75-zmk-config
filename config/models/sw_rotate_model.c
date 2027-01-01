/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <stddef.h>

#include <app/sw_rotate_model.h>

#define BITS_PER_ITEM 8

enum sw_rotate_init_result
sw_rotate_model_init(struct sw_rotate_model *model, uint16_t src_width, uint16_t src_height,
		     uint16_t dst_width, uint16_t dst_height, bool startup_hidden)
{
	if (model == NULL) {
		return SW_ROTATE_INIT_WIDTH_MISMATCH;
	}

	if (src_width != dst_height) {
		return SW_ROTATE_INIT_WIDTH_MISMATCH;
	}

	if (src_height != dst_width) {
		return SW_ROTATE_INIT_HEIGHT_MISMATCH;
	}

	model->src_width = src_width;
	model->src_height = src_height;
	model->dst_width = dst_width;
	model->dst_height = dst_height;
	model->startup_hidden = startup_hidden;

	return SW_ROTATE_INIT_OK;
}

bool sw_rotate_model_hidden(const struct sw_rotate_model *model)
{
	return model != NULL && model->startup_hidden;
}

void sw_rotate_model_reveal(struct sw_rotate_model *model)
{
	if (model != NULL) {
		model->startup_hidden = false;
	}
}

enum sw_rotate_transform_result
sw_rotate_model_write(const struct sw_rotate_model *model, uint16_t x, uint16_t y,
		      uint16_t width, uint16_t height, uint32_t pitch, uint32_t buf_size,
		      const uint8_t *src, uint8_t *dst, struct sw_rotate_write_info *out)
{
	if (model == NULL || src == NULL || dst == NULL || out == NULL || pitch != width ||
	    width % BITS_PER_ITEM != 0) {
		return SW_ROTATE_TRANSFORM_UNSUPPORTED;
	}

	const uint16_t sw = width / BITS_PER_ITEM;
	const uint32_t required = (uint32_t)sw * (uint32_t)height;

	if (buf_size < required) {
		return SW_ROTATE_TRANSFORM_UNSUPPORTED;
	}

	const uint16_t sh = height;

	for (uint16_t sy = 0; sy < sh; sy++) {
		for (uint16_t sx = 0; sx < sw; sx++) {
			const uint16_t dx = (height - 1) - sy;
			const uint16_t dy = sx;

			dst[dx + sh * dy] = src[sw * sy + sx];
		}
	}

	out->dst_x = model->dst_width - y - height;
	out->dst_y = x;
	out->width = height;
	out->height = width;
	out->buf_size = buf_size;
	out->reveal = model->startup_hidden && x == 0 && y == 0 && width == model->src_width &&
		      height == model->src_height;

	return SW_ROTATE_TRANSFORM_OK;
}
