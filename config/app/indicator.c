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

#define STRIP_CHOSEN          DT_CHOSEN(zmk_underglow)
#define STRIP_INDICATOR_LABEL "STATUS"
#define INDICATOR_DEFAULT_HUE 120
#define INDICATOR_DEFAULT_SATURATION 100
#define INDICATOR_SAVE_DEBOUNCE_MS 300
#define INDICATOR_PREVIEW_MS 2000
#define INDICATOR_ANIM_TICK_MS 33
#define INDICATOR_BREATHE_PERIOD_MS 2400
#define INDICATOR_SPECTRUM_PERIOD_MS 4000
#define INDICATOR_SWIRL_PERIOD_MS 2000
#define INDICATOR_SWIRL_PULSE_PERIOD_MS 1200
#define INDICATOR_BREATHE_MIN_PERCENT 15
#define INDICATOR_SWIRL_MIN_PERCENT 30

#define RGB(R, G, B)  ((struct led_rgb){.r = (R), .g = (G), .b = (B)})
#define BRI(rgb, bri) RGB(rgb.r *bri / 255, rgb.g * bri / 255, rgb.b * bri / 255)

static const struct device *led_strip;

static struct indicator_settings settings = {
	.enable = true,
	.brightness = CONFIG_HW75_INDICATOR_BRIGHTNESS_ACTIVE,
	.hue = INDICATOR_DEFAULT_HUE,
	.saturation = INDICATOR_DEFAULT_SATURATION,
	.effect = INDICATOR_EFFECT_SOLID,
};

static struct k_mutex lock;

static uint32_t state = 0;

static struct led_rgb hsb_to_rgb(uint16_t hue, uint8_t saturation)
{
	uint8_t sector = hue / 60;
	float s = saturation / 100.0f;
	float f = (float)hue / 360.0f * 6.0f - sector;
	float p = 1.0f - s;
	float q = 1.0f - f * s;
	float t = 1.0f - (1.0f - f) * s;
	float r = 0.0f, g = 0.0f, b = 0.0f;

	switch (sector % 6) {
	case 0:
		r = 1.0f;
		g = t;
		b = p;
		break;
	case 1:
		r = q;
		g = 1.0f;
		b = p;
		break;
	case 2:
		r = p;
		g = 1.0f;
		b = t;
		break;
	case 3:
		r = p;
		g = q;
		b = 1.0f;
		break;
	case 4:
		r = t;
		g = p;
		b = 1.0f;
		break;
	case 5:
		r = 1.0f;
		g = p;
		b = q;
		break;
	}

	return RGB((uint8_t)(r * 255.0f), (uint8_t)(g * 255.0f), (uint8_t)(b * 255.0f));
}

static uint8_t indicator_triangle_wave(uint32_t elapsed_ms, uint32_t period_ms)
{
	uint32_t phase = elapsed_ms % period_ms;
	uint32_t half = period_ms / 2;
	uint32_t value = phase < half ? phase : period_ms - phase;

	return (uint8_t)(value * 255 / half);
}

static uint8_t indicator_scale_brightness(uint8_t brightness, uint8_t min_percent, uint8_t wave)
{
	uint32_t percent = min_percent + (uint32_t)(100 - min_percent) * wave / 255;

	return (uint8_t)((uint32_t)brightness * percent / 100);
}

static uint16_t indicator_rotate_hue(uint16_t base, uint32_t elapsed_ms, uint32_t period_ms)
{
	uint32_t hue = (uint32_t)base + (elapsed_ms % period_ms) * 360 / period_ms;

	return (uint16_t)(hue % 360);
}

static struct led_rgb indicator_frame(uint32_t elapsed_ms)
{
	bool busy = state != 0;
	uint16_t hue = busy ? 0 : settings.hue;
	uint8_t saturation = busy ? 100 : settings.saturation;
	uint8_t brightness = settings.brightness;

	switch (settings.effect) {
	case INDICATOR_EFFECT_BREATHE:
		brightness = indicator_scale_brightness(
			brightness, INDICATOR_BREATHE_MIN_PERCENT,
			indicator_triangle_wave(elapsed_ms, INDICATOR_BREATHE_PERIOD_MS));
		break;
	case INDICATOR_EFFECT_SPECTRUM:
		if (!busy) {
			hue = indicator_rotate_hue(hue, elapsed_ms, INDICATOR_SPECTRUM_PERIOD_MS);
		}
		break;
	case INDICATOR_EFFECT_SWIRL:
		if (!busy) {
			hue = indicator_rotate_hue(hue, elapsed_ms, INDICATOR_SWIRL_PERIOD_MS);
		}
		brightness = indicator_scale_brightness(
			brightness, INDICATOR_SWIRL_MIN_PERCENT,
			indicator_triangle_wave(elapsed_ms, INDICATOR_SWIRL_PULSE_PERIOD_MS));
		break;
	case INDICATOR_EFFECT_SOLID:
	default:
		break;
	}

	struct led_rgb color = hsb_to_rgb(hue, saturation);
	return BRI(color, brightness);
}

static void indicator_show(struct led_rgb color)
{
	unsigned int key = irq_lock();
	led_strip_remap_set(led_strip, STRIP_INDICATOR_LABEL, &color);
	irq_unlock(key);
}

static void indicator_apply(void)
{
	if (!settings.enable) {
		unsigned int key = irq_lock();
		led_strip_remap_clear(led_strip, STRIP_INDICATOR_LABEL);
		irq_unlock(key);
		return;
	}

	struct led_rgb color = indicator_frame((uint32_t)k_uptime_get());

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
#define INDICATOR_SETTINGS_VERSION 2

struct indicator_settings_legacy {
	bool enable;
	uint8_t brightness_active;
	uint8_t brightness_inactive;
};

struct indicator_settings_old {
	bool enable;
	uint8_t brightness_active;
	uint8_t brightness_inactive;
	uint16_t hue;
	uint8_t saturation;
};

struct indicator_settings_v2 {
	uint8_t version;
	bool enable;
	uint16_t brightness;
	uint16_t hue;
	uint8_t saturation;
	uint8_t effect;
	uint16_t reserved; // Keeps layout distinct from legacy 8-byte settings.
};

BUILD_ASSERT(sizeof(struct indicator_settings_legacy) == 3,
	     "Legacy indicator settings size changed");
BUILD_ASSERT(sizeof(struct indicator_settings_old) == 8, "Old indicator settings size changed");
BUILD_ASSERT(sizeof(struct indicator_settings_v2) == 10, "Indicator settings size changed");

static int indicator_settings_load_cb(const char *name, size_t len, settings_read_cb read_cb,
				      void *cb_arg, void *param)
{
	const char *next;
	int ret;

	if (!settings_name_steq(name, "settings", &next) || next) {
		return 0;
	}

	if (len == sizeof(struct indicator_settings_legacy)) {
		struct indicator_settings_legacy legacy;

		ret = read_cb(cb_arg, &legacy, sizeof(legacy));
		if (ret < 0) {
			LOG_ERR("Failed to read legacy indicator settings: %d", ret);
			return 0;
		}

		settings.enable = legacy.enable;
		settings.brightness = legacy.brightness_active;
		settings.hue = INDICATOR_DEFAULT_HUE;
		settings.saturation = INDICATOR_DEFAULT_SATURATION;
		settings.effect = INDICATOR_EFFECT_SOLID;
		LOG_DBG("Migrated legacy indicator settings");
		return 0;
	}

	if (len == sizeof(struct indicator_settings_old)) {
		struct indicator_settings_old old;

		ret = read_cb(cb_arg, &old, sizeof(old));
		if (ret < 0) {
			LOG_ERR("Failed to read indicator settings: %d", ret);
			return 0;
		}

		settings.enable = old.enable;
		settings.brightness = old.brightness_active;
		settings.hue = old.hue < 360 ? old.hue : INDICATOR_DEFAULT_HUE;
		settings.saturation =
			old.saturation <= 100 ? old.saturation : INDICATOR_DEFAULT_SATURATION;
		settings.effect = INDICATOR_EFFECT_SOLID;
		LOG_DBG("Migrated indicator settings");
		return 0;
	}

	if (len != sizeof(struct indicator_settings_v2)) {
		LOG_ERR("Invalid indicator settings size: %d", len);
		return 0;
	}

	struct indicator_settings_v2 stored;

	ret = read_cb(cb_arg, &stored, sizeof(stored));
	if (ret < 0) {
		LOG_ERR("Failed to read indicator settings: %d", ret);
		return 0;
	}

	if (stored.version != INDICATOR_SETTINGS_VERSION) {
		LOG_ERR("Unsupported indicator settings version: %u", stored.version);
		return 0;
	}

	settings.enable = stored.enable;
	settings.brightness = stored.brightness <= 255 ? (uint8_t)stored.brightness
						       : CONFIG_HW75_INDICATOR_BRIGHTNESS_ACTIVE;
	settings.hue = stored.hue < 360 ? stored.hue : INDICATOR_DEFAULT_HUE;
	settings.saturation =
		stored.saturation <= 100 ? stored.saturation : INDICATOR_DEFAULT_SATURATION;
	settings.effect =
		stored.effect <= INDICATOR_EFFECT_SWIRL ? stored.effect : INDICATOR_EFFECT_SOLID;

	LOG_DBG("Loaded indicator settings");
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

	struct led_rgb color = indicator_frame((uint32_t)k_uptime_get());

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
	settings.hue = hue < 360 ? hue : INDICATOR_DEFAULT_HUE;
	indicator_save_settings();
	post_indicator_update();
}

void indicator_set_saturation(uint8_t saturation)
{
	settings.saturation = saturation <= 100 ? saturation : INDICATOR_DEFAULT_SATURATION;
	indicator_save_settings();
	post_indicator_update();
}

void indicator_set_effect(uint8_t effect)
{
	settings.effect = effect <= INDICATOR_EFFECT_SWIRL ? effect : INDICATOR_EFFECT_SOLID;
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
