/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <zephyr/settings/settings.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zephyr/drivers/display.h>

#include <zmk/event_manager.h>
#include <app/events/eink_state_changed.h>

#include <app/eink_state_model.h>

#include "eink_app.h"

#define EINK_NODE DT_ALIAS(eink)
#define EINK_WIDTH DT_PROP(EINK_NODE, width)
#define EINK_HEIGHT DT_PROP(EINK_NODE, height)
#define EINK_FRAME_BYTES ((size_t)(EINK_WIDTH) / 8U * (size_t)(EINK_HEIGHT))
#define EINK_RECORD_SIZE (EINK_STATE_HEADER_SIZE + EINK_FRAME_BYTES)
#define EINK_SETTINGS_SUBTREE "app/eink"
#define EINK_SETTINGS_KEY "image"

BUILD_ASSERT(EINK_WIDTH % 8 == 0, "E-Ink width must be byte aligned");

static const struct device *eink = DEVICE_DT_GET(EINK_NODE);

static uint8_t eink_record[EINK_RECORD_SIZE];
static struct eink_state_model eink_state;

ZMK_EVENT_IMPL(app_eink_state_changed);

const struct eink_state_model *eink_app_get_state(void)
{
	return &eink_state;
}

#ifdef CONFIG_SETTINGS
static int eink_settings_load_cb(const char *name, size_t len, settings_read_cb read_cb,
				 void *cb_arg, void *param)
{
	ARG_UNUSED(param);

	const char *next;

	if (!settings_name_steq(name, EINK_SETTINGS_KEY, &next) || next) {
		return 0;
	}

	if (len != sizeof(eink_record)) {
		LOG_ERR("Invalid E-Ink state size: %d", len);
		return 0;
	}

	int ret = read_cb(cb_arg, eink_record, sizeof(eink_record));
	if (ret < 0 || (size_t)ret != len) {
		LOG_ERR("Failed to read E-Ink state: %d", ret);
	}

	return 0;
}

static void eink_save_state(void)
{
	int ret = settings_save_one(EINK_SETTINGS_SUBTREE "/" EINK_SETTINGS_KEY,
				    eink_state_model_record(&eink_state),
				    eink_state_model_record_size(&eink_state));
	if (ret != 0) {
		LOG_ERR("Failed saving E-Ink state: %d", ret);
	} else {
		LOG_DBG("Saved E-Ink state");
	}
}
#else
static void eink_save_state(void)
{
}
#endif

int eink_update(const uint8_t *image, uint32_t image_len, bool partial,
		const struct eink_state_info *info)
{
	return eink_update_region(image, image_len, 0, 0, EINK_WIDTH, EINK_HEIGHT, partial, info);
}

int eink_update_region(const uint8_t *image, uint32_t image_len, uint32_t x, uint32_t y,
		       uint32_t width, uint32_t height, bool partial,
		       const struct eink_state_info *info)
{
	if (image == NULL || width == 0 || height == 0 || x >= EINK_WIDTH || y >= EINK_HEIGHT ||
	    width > EINK_WIDTH - x || height > EINK_HEIGHT - y) {
		LOG_ERR("Invalid partial update region: (%d, %d, %d, %d)", x, y, width, height);
		return -EINVAL;
	}

	if (image_len != width * height / 8) {
		LOG_ERR("Invalid image length: %d", image_len);
		return -EINVAL;
	}

	struct display_buffer_descriptor desc = {
		.buf_size = image_len,
		.width = width,
		.height = height,
		.pitch = width,
	};

	LOG_DBG("Start updating E-Ink");

	ZMK_EVENT_RAISE(new_app_eink_state_changed((struct app_eink_state_changed){
		.busy = true,
	}));

	int ret = 0;

	if (!partial) {
		ret = display_blanking_on(eink);
		if (ret != 0) {
			LOG_ERR("Failed preparing E-ink update: %d", ret);
		}
	}

	if (ret == 0) {
		ret = display_write(eink, x, y, &desc, image);
		if (ret != 0) {
			LOG_ERR("Failed updating E-ink image: %d", ret);
		}
	}

	if (!partial) {
		int blank_ret = display_blanking_off(eink);

		if (blank_ret != 0) {
			LOG_ERR("Failed finishing E-ink update: %d", blank_ret);
			if (ret == 0) {
				ret = blank_ret;
			}
		}
	}

	if (ret == 0) {
		bool recorded;

		if (x == 0 && y == 0 && width == EINK_WIDTH && height == EINK_HEIGHT) {
			recorded = eink_state_model_set_full(&eink_state, info, image, image_len);
		} else {
			recorded = eink_state_model_set_region(
				&eink_state, (uint16_t)x, (uint16_t)y, (uint16_t)width,
				(uint16_t)height, image, image_len, info);
		}

		if (recorded) {
			eink_save_state();
		} else {
			LOG_ERR("Failed recording E-Ink state");
		}
	}

	ZMK_EVENT_RAISE(new_app_eink_state_changed((struct app_eink_state_changed){
		.busy = false,
	}));

	LOG_DBG("E-Ink update finished: %d", ret);

	return ret;
}

static int eink_app_init(const struct device *dev)
{
	ARG_UNUSED(dev);

	if (!eink_state_model_init(&eink_state, eink_record, sizeof(eink_record), EINK_WIDTH,
				   EINK_HEIGHT)) {
		LOG_ERR("Invalid E-Ink state buffer");
		return -EINVAL;
	}

#ifdef CONFIG_SETTINGS
	int ret = settings_subsys_init();
	if (ret) {
		LOG_ERR("Failed to initializing settings subsys: %d", ret);
	}

	ret = settings_load_subtree_direct(EINK_SETTINGS_SUBTREE, eink_settings_load_cb, NULL);
	if (ret) {
		LOG_ERR("Failed to load E-Ink state: %d", ret);
	}
#endif

	if (eink_state_model_load(&eink_state)) {
		LOG_DBG("Loaded E-Ink state");
	}

	return 0;
}

SYS_INIT(eink_app_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
