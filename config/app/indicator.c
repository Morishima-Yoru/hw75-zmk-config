/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/settings/settings.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zephyr/drivers/led_strip_remap.h>

#include <zmk/workqueue.h>

#include <app/indicator.h>
#include <app/indicator_effect.h>
#include <app/indicator_settings.h>

#define STRIP_CHOSEN          DT_CHOSEN(zmk_underglow)
#define STRIP_INDICATOR_LABEL "STATUS"
#define INDICATOR_SAVE_DEBOUNCE_MS 300
#define INDICATOR_PREVIEW_MS 2000
#define INDICATOR_ANIM_TICK_MS 33

static const struct device *led_strip;

static struct indicator_settings settings = {
	.enable = true,
	.brightness = CONFIG_HW75_INDICATOR_BRIGHTNESS_ACTIVE,
	.hue = INDICATOR_SETTINGS_DEFAULT_HUE,
	.saturation = INDICATOR_SETTINGS_DEFAULT_SATURATION,
	.effect = INDICATOR_SETTINGS_DEFAULT_EFFECT,
};

static struct k_mutex lock;

static uint32_t state = 0;

static void indicator_show(struct led_rgb color)
{
	unsigned int key = irq_lock();
	led_strip_remap_set(led_strip, STRIP_INDICATOR_LABEL, &color);
	irq_unlock(key);
}

static struct led_rgb indicator_current_color(void)
{
	struct indicator_rgb color =
		indicator_effect_frame(&settings, (uint32_t)k_uptime_get(), state != 0);

	return (struct led_rgb){
		.r = color.r,
		.g = color.g,
		.b = color.b,
	};
}

static void indicator_apply(void)
{
	if (!settings.enable) {
		unsigned int key = irq_lock();
		led_strip_remap_clear(led_strip, STRIP_INDICATOR_LABEL);
		irq_unlock(key);
		return;
	}

	struct led_rgb color = indicator_current_color();

	LOG_DBG("Update indicator, effect: %u, brightness: %u, color: %02X%02X%02X",
		settings.effect, settings.brightness, color.r, color.g, color.b);

	indicator_show(color);
}

static void indicator_update(struct k_work *work)
{
	ARG_UNUSED(work);
	indicator_apply();
}

K_WORK_DEFINE(indicator_update_work, indicator_update);

static inline void post_indicator_update(void)
{
	k_work_submit_to_queue(zmk_workqueue_lowprio_work_q(), &indicator_update_work);
}

static void indicator_anim_tick(struct k_work *work);

K_WORK_DELAYABLE_DEFINE(indicator_anim_work, indicator_anim_tick);

static void indicator_anim_tick(struct k_work *work)
{
	ARG_UNUSED(work);

	if (!settings.enable || settings.effect == INDICATOR_EFFECT_SOLID) {
		return;
	}

	post_indicator_update();
	k_work_reschedule(&indicator_anim_work, K_MSEC(INDICATOR_ANIM_TICK_MS));
}

static void indicator_anim_sync(void)
{
	if (settings.enable && settings.effect != INDICATOR_EFFECT_SOLID) {
		k_work_reschedule(&indicator_anim_work, K_MSEC(INDICATOR_ANIM_TICK_MS));
	} else {
		k_work_cancel_delayable(&indicator_anim_work);
	}
}

uint32_t indicator_set_bits(uint32_t bits)
{
	k_mutex_lock(&lock, K_FOREVER);
	state |= bits;
	k_mutex_unlock(&lock);
	post_indicator_update();
	return state;
}

uint32_t indicator_clear_bits(uint32_t bits)
{
	k_mutex_lock(&lock, K_FOREVER);
	state &= ~bits;
	k_mutex_unlock(&lock);
	post_indicator_update();
	return state;
}

#ifdef CONFIG_SETTINGS
static int indicator_settings_load_cb(const char *name, size_t len, settings_read_cb read_cb,
				      void *cb_arg, void *param)
{
	const char *next;
	int ret;

	if (!settings_name_steq(name, "settings", &next) || next) {
		return 0;
	}

	if (len != sizeof(struct indicator_settings_legacy) &&
	    len != sizeof(struct indicator_settings_old) &&
	    len != sizeof(struct indicator_settings_v2)) {
		LOG_ERR("Invalid indicator settings size: %d", len);
		return 0;
	}

	uint8_t raw[sizeof(struct indicator_settings_v2)];

	ret = read_cb(cb_arg, raw, len);
	if (ret < 0) {
		if (len == sizeof(struct indicator_settings_legacy)) {
			LOG_ERR("Failed to read legacy indicator settings: %d", ret);
		} else {
			LOG_ERR("Failed to read indicator settings: %d", ret);
		}
		return 0;
	}

	struct indicator_settings loaded;
	enum indicator_settings_decode_result result =
		indicator_settings_decode(raw, len, CONFIG_HW75_INDICATOR_BRIGHTNESS_ACTIVE,
					  &loaded);
	if (result == INDICATOR_SETTINGS_DECODE_UNSUPPORTED_VERSION) {
		LOG_ERR("Unsupported indicator settings version: %u", raw[0]);
		return 0;
	}
	if (result != INDICATOR_SETTINGS_DECODE_OK) {
		LOG_ERR("Invalid indicator settings size: %d", len);
		return 0;
	}

	settings = loaded;

	if (len == sizeof(struct indicator_settings_legacy)) {
		LOG_DBG("Migrated legacy indicator settings");
	} else if (len == sizeof(struct indicator_settings_old)) {
		LOG_DBG("Migrated indicator settings");
	} else {
		LOG_DBG("Loaded indicator settings");
	}

	return 0;
}

static void indicator_save_settings_work(struct k_work *work)
{
	ARG_UNUSED(work);
	struct indicator_settings_v2 stored = {
		.version = INDICATOR_SETTINGS_VERSION,
		.enable = settings.enable,
		.brightness = settings.brightness,
		.hue = settings.hue,
		.saturation = settings.saturation,
		.effect = settings.effect,
		.reserved = 0,
	};
	int ret = settings_save_one("app/indicator/settings", &stored, sizeof(stored));
	if (ret != 0) {
		LOG_ERR("Failed saving settings: %d", ret);
	} else {
		LOG_DBG("Saved indicator settings");
	}
}

K_WORK_DELAYABLE_DEFINE(indicator_save_work, indicator_save_settings_work);
#endif

int indicator_save_settings(void)
{
#ifdef CONFIG_SETTINGS
	int ret = k_work_reschedule(&indicator_save_work, K_MSEC(INDICATOR_SAVE_DEBOUNCE_MS));
	return MIN(ret, 0);
#else
	return 0;
#endif
}

static void indicator_clear_preview(struct k_work *work)
{
	ARG_UNUSED(work);
	post_indicator_update();
}

K_WORK_DELAYABLE_DEFINE(indicator_clear_preview_work, indicator_clear_preview);

static void indicator_preview_brightness(void)
{
	if (!settings.enable) {
		return;
	}

	struct led_rgb color = indicator_current_color();

	LOG_DBG("Preview indicator, brightness: %u, color: %02X%02X%02X", settings.brightness,
		color.r, color.g, color.b);

	indicator_show(color);
	k_work_reschedule(&indicator_clear_preview_work, K_MSEC(INDICATOR_PREVIEW_MS));
}

void indicator_set_enable(bool enable)
{
	settings.enable = enable;
	indicator_save_settings();
	indicator_anim_sync();
	post_indicator_update();
}

void indicator_set_brightness(uint8_t brightness)
{
	settings.brightness = brightness;
	indicator_save_settings();
	indicator_preview_brightness();
}

void indicator_set_hue(uint16_t hue)
{
	settings.hue = indicator_settings_normalize_hue(hue);
	indicator_save_settings();
	post_indicator_update();
}

void indicator_set_saturation(uint8_t saturation)
{
	settings.saturation = indicator_settings_normalize_saturation(saturation);
	indicator_save_settings();
	post_indicator_update();
}

void indicator_set_effect(uint8_t effect)
{
	settings.effect = indicator_settings_normalize_effect(effect);
	indicator_save_settings();
	indicator_anim_sync();
	post_indicator_update();
}

const struct indicator_settings *indicator_get_settings(void)
{
	return &settings;
}

static int indicator_init(const struct device *dev)
{
	ARG_UNUSED(dev);
	int ret;

	led_strip = DEVICE_DT_GET(STRIP_CHOSEN);

#ifdef CONFIG_SETTINGS
	ret = settings_subsys_init();
	if (ret) {
		LOG_ERR("Failed to initializing settings subsys: %d", ret);
	}

	ret = settings_load_subtree_direct("app/indicator", indicator_settings_load_cb, NULL);
	if (ret) {
		LOG_ERR("Failed to load indicator settings: %d", ret);
	}
#endif

	k_mutex_init(&lock);
	indicator_anim_sync();
	k_work_submit_to_queue(zmk_workqueue_lowprio_work_q(), &indicator_update_work);

	return 0;
}

SYS_INIT(indicator_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
