/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_display_sw_rotate

#include <zephyr/drivers/display.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include <app/sw_rotate_model.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define BITS_PER_ITEM 8

/* Run after the display controller drivers to keep the panel blank during startup. */
#define SW_ROTATE_INIT_PRIORITY 86

BUILD_ASSERT(CONFIG_DISPLAY_INIT_PRIORITY < SW_ROTATE_INIT_PRIORITY,
	     "sw_rotate must initialize after the display controllers");

struct sw_rotate_data {
	uint8_t *buffer;
	struct sw_rotate_model model;
};

struct sw_rotate_config {
	const struct device *dst;
	uint16_t dst_width;
	uint16_t dst_height;
	uint16_t src_width;
	uint16_t src_height;
	uint8_t reveal_contrast;
};

static int sw_rotate_blanking_on(const struct device *dev)
{
	const struct sw_rotate_config *config = dev->config;

	return display_blanking_on(config->dst);
}

static int sw_rotate_blanking_off(const struct device *dev)
{
	const struct sw_rotate_config *config = dev->config;
	const struct sw_rotate_data *data = dev->data;

	if (sw_rotate_model_hidden(&data->model)) {
		return 0;
	}

	return display_blanking_off(config->dst);
}

static int sw_rotate_write(const struct device *dev, const uint16_t x, const uint16_t y,
			   const struct display_buffer_descriptor *desc, const void *buf)
{
	struct sw_rotate_data *data = dev->data;
	const struct sw_rotate_config *config = dev->config;
	struct sw_rotate_write_info info;

	enum sw_rotate_transform_result result = sw_rotate_model_write(
		&data->model, x, y, desc->width, desc->height, desc->pitch, desc->buf_size,
		(const uint8_t *)buf, data->buffer, &info);

	if (result != SW_ROTATE_TRANSFORM_OK) {
		LOG_ERR("Unsupported mode");
		return -1;
	}

	const struct display_buffer_descriptor desc_rot = {
		.buf_size = info.buf_size,
		.width = info.width,
		.height = info.height,
		.pitch = info.width,
	};

	int ret = display_write(config->dst, info.dst_x, info.dst_y, &desc_rot, data->buffer);

	if (ret == 0 && info.reveal) {
		sw_rotate_model_reveal(&data->model);
		display_set_contrast(config->dst, config->reveal_contrast);
		display_blanking_off(config->dst);
	}

	return ret;
}

static int sw_rotate_read(const struct device *dev, const uint16_t x, const uint16_t y,
			  const struct display_buffer_descriptor *desc, void *buf)
{
	LOG_ERR("Unsupported");
	return -ENOTSUP;
}

static void *sw_rotate_get_framebuffer(const struct device *dev)
{
	LOG_ERR("Unsupported");
	return NULL;
}

static int sw_rotate_set_brightness(const struct device *dev, const uint8_t brightness)
{
	const struct sw_rotate_config *config = dev->config;

	return display_set_brightness(config->dst, brightness);
}

static int sw_rotate_set_contrast(const struct device *dev, const uint8_t contrast)
{
	const struct sw_rotate_config *config = dev->config;

	return display_set_contrast(config->dst, contrast);
}

static void sw_rotate_get_capabilities(const struct device *dev,
				       struct display_capabilities *capabilities)
{
	const struct sw_rotate_config *config = dev->config;

	display_get_capabilities(config->dst, capabilities);
	capabilities->x_resolution = config->src_width;
	capabilities->y_resolution = config->src_height;
	if (capabilities->screen_info & SCREEN_INFO_MONO_VTILED) {
		capabilities->screen_info &= ~SCREEN_INFO_MONO_VTILED;
	} else {
		capabilities->screen_info |= SCREEN_INFO_MONO_VTILED;
	}
}

static int sw_rotate_set_pixel_format(const struct device *dev,
				      const enum display_pixel_format pixel_format)
{
	const struct sw_rotate_config *config = dev->config;

	return display_set_pixel_format(config->dst, pixel_format);
}

static int sw_rotate_set_orientation(const struct device *dev,
				     const enum display_orientation orientation)
{
	LOG_ERR("Unsupported");
	return -ENOTSUP;
}

static int sw_rotate_init(const struct device *dev)
{
	const struct sw_rotate_config *config = dev->config;
	struct sw_rotate_data *data = dev->data;

	enum sw_rotate_init_result result = sw_rotate_model_init(
		&data->model, config->src_width, config->src_height, config->dst_width,
		config->dst_height, config->reveal_contrast != 0);

	if (result == SW_ROTATE_INIT_WIDTH_MISMATCH) {
		LOG_ERR("%s: width (%d) should be the same with the height of device %s (%d)",
			dev->name, config->src_width, config->dst->name, config->dst_height);
		return -EINVAL;
	}

	if (result == SW_ROTATE_INIT_HEIGHT_MISMATCH) {
		LOG_ERR("%s: height (%d) should be the same with the width of device %s (%d)",
			dev->name, config->src_height, config->dst->name, config->dst_width);
		return -EINVAL;
	}

	if (sw_rotate_model_hidden(&data->model)) {
		display_set_contrast(config->dst, 0);

		int err = display_blanking_on(config->dst);

		if (err < 0) {
			LOG_ERR("Failed to blank display during init: %d", err);
		}
	}

	LOG_DBG("Bond display %s (%d x %d)", config->dst->name, config->dst_width,
		config->dst_height);

	return 0;
}

static const struct display_driver_api sw_rotate_api = {
	.blanking_on = sw_rotate_blanking_on,
	.blanking_off = sw_rotate_blanking_off,
	.write = sw_rotate_write,
	.read = sw_rotate_read,
	.get_framebuffer = sw_rotate_get_framebuffer,
	.set_brightness = sw_rotate_set_brightness,
	.set_contrast = sw_rotate_set_contrast,
	.get_capabilities = sw_rotate_get_capabilities,
	.set_pixel_format = sw_rotate_set_pixel_format,
	.set_orientation = sw_rotate_set_orientation,
};

#define SW_ROTATE_BUFFER_SIZE(n)                                                                   \
	(DT_INST_PROP(n, height) * DT_INST_PROP_OR(n, buffer_lines, 32) / BITS_PER_ITEM)

#define SW_ROTATE_INIT(n)                                                                          \
	static uint8_t sw_rotate_buffer_##n[SW_ROTATE_BUFFER_SIZE(n)] = {};                        \
                                                                                                   \
	static struct sw_rotate_data sw_rotate_data_##n = {                                        \
		.buffer = sw_rotate_buffer_##n,                                                    \
	};                                                                                         \
                                                                                                   \
	static const struct sw_rotate_config sw_rotate_config_##n = {                              \
		.dst = DEVICE_DT_GET(DT_INST_PHANDLE(n, display)),                                 \
		.dst_width = DT_INST_PROP_BY_PHANDLE(n, display, width),                           \
		.dst_height = DT_INST_PROP_BY_PHANDLE(n, display, height),                         \
		.src_width = DT_INST_PROP(n, width),                                               \
		.src_height = DT_INST_PROP(n, height),                                             \
		.reveal_contrast = DT_INST_PROP_OR(n, reveal_contrast, 0),                         \
	};                                                                                         \
                                                                                                   \
	DEVICE_DT_INST_DEFINE(n, sw_rotate_init, NULL, &sw_rotate_data_##n, &sw_rotate_config_##n, \
			      POST_KERNEL, SW_ROTATE_INIT_PRIORITY, &sw_rotate_api);

DT_INST_FOREACH_STATUS_OKAY(SW_ROTATE_INIT)
