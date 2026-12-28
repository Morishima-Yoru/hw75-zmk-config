/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_config.h>

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/settings/settings.h>
#include <zephyr/spinlock.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define SCREEN_SETTINGS_SUBTREE "app/screen"

static struct k_spinlock config_lock;
static struct app_screen_config current_config = {
	.long_press_ms = APP_SCREEN_LONG_PRESS_MS_DEFAULT,
	.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_DEFAULT,
	.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_DEFAULT,
};
static uint8_t current_page = APP_SCREEN_PAGE_FUNCTIONS;
static uint8_t current_language = APP_SCREEN_LANGUAGE_DEFAULT;

static uint16_t clamp_u16(uint16_t value, uint16_t min, uint16_t max)
{
	if (value < min) {
		return min;
	}
	if (value > max) {
		return max;
	}
	return value;
}

static bool config_valid(const struct app_screen_config *cfg)
{
	return cfg->long_press_ms >= APP_SCREEN_LONG_PRESS_MS_MIN &&
	       cfg->long_press_ms <= APP_SCREEN_LONG_PRESS_MS_MAX &&
	       cfg->heat_half_life_ms >= APP_SCREEN_HEAT_HALF_LIFE_MS_MIN &&
	       cfg->heat_half_life_ms <= APP_SCREEN_HEAT_HALF_LIFE_MS_MAX &&
	       cfg->wpm_window_s >= APP_SCREEN_WPM_WINDOW_S_MIN &&
	       cfg->wpm_window_s <= APP_SCREEN_WPM_WINDOW_S_MAX;
}

struct app_screen_config screen_config_get(void)
{
	struct app_screen_config cfg;
	k_spinlock_key_t key = k_spin_lock(&config_lock);

	cfg = current_config;

	k_spin_unlock(&config_lock, key);
	return cfg;
}

uint16_t screen_config_long_press_ms(void)
{
	return screen_config_get().long_press_ms;
}

uint16_t screen_config_heat_half_life_ms(void)
{
	return screen_config_get().heat_half_life_ms;
}

uint16_t screen_config_wpm_window_s(void)
{
	return screen_config_get().wpm_window_s;
}

int screen_config_set(const struct app_screen_config *cfg)
{
	struct app_screen_config next;
	k_spinlock_key_t key;

	if (cfg == NULL) {
		return -EINVAL;
	}

	next.long_press_ms = clamp_u16(cfg->long_press_ms, APP_SCREEN_LONG_PRESS_MS_MIN,
				       APP_SCREEN_LONG_PRESS_MS_MAX);
	next.heat_half_life_ms = clamp_u16(cfg->heat_half_life_ms,
					   APP_SCREEN_HEAT_HALF_LIFE_MS_MIN,
					   APP_SCREEN_HEAT_HALF_LIFE_MS_MAX);
	next.wpm_window_s =
		clamp_u16(cfg->wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MIN,
			  APP_SCREEN_WPM_WINDOW_S_MAX);

	key = k_spin_lock(&config_lock);
	current_config = next;
	k_spin_unlock(&config_lock, key);

	int ret = settings_save_one(SCREEN_SETTINGS_SUBTREE "/config", &next, sizeof(next));
	if (ret != 0) {
		LOG_ERR("Failed saving screen config: %d", ret);
	}

	return ret;
}

uint8_t screen_config_page_get(void)
{
	uint8_t page;
	k_spinlock_key_t key = k_spin_lock(&config_lock);

	page = current_page;

	k_spin_unlock(&config_lock, key);
	return page;
}

int screen_config_page_set(uint8_t page)
{
	if (page >= APP_SCREEN_PAGE_COUNT) {
		return -EINVAL;
	}

	k_spinlock_key_t key = k_spin_lock(&config_lock);
	bool unchanged = (current_page == page);
	current_page = page;
	k_spin_unlock(&config_lock, key);

	if (unchanged) {
		return 0;
	}

	int ret = settings_save_one(SCREEN_SETTINGS_SUBTREE "/page", &page, sizeof(page));
	if (ret != 0) {
		LOG_ERR("Failed saving screen page: %d", ret);
	}

	return ret;
}

uint8_t screen_config_language_get(void)
{
	uint8_t language;
	k_spinlock_key_t key = k_spin_lock(&config_lock);

	language = current_language;

	k_spin_unlock(&config_lock, key);
	return language;
}

int screen_config_language_set(uint8_t language)
{
	if (language >= APP_SCREEN_LANGUAGE_COUNT) {
		return -EINVAL;
	}

	k_spinlock_key_t key = k_spin_lock(&config_lock);
	bool unchanged = (current_language == language);
	current_language = language;
	k_spin_unlock(&config_lock, key);

	if (unchanged) {
		return 0;
	}

	int ret = settings_save_one(SCREEN_SETTINGS_SUBTREE "/language", &language,
				    sizeof(language));
	if (ret != 0) {
		LOG_ERR("Failed saving screen language: %d", ret);
	}

	return ret;
}

static int screen_settings_load_cb(const char *name, size_t len, settings_read_cb read_cb,
				   void *cb_arg, void *param)
{
	ARG_UNUSED(param);

	const char *next;

	if (settings_name_steq(name, "config", &next) && !next) {
		struct app_screen_config loaded;

		if (len != sizeof(loaded)) {
			LOG_ERR("Invalid screen config size: %d", len);
			return -EINVAL;
		}

		int ret = read_cb(cb_arg, &loaded, sizeof(loaded));
		if (ret < 0) {
			LOG_ERR("Failed reading screen config: %d", ret);
			return ret;
		}

		if (config_valid(&loaded)) {
			k_spinlock_key_t key = k_spin_lock(&config_lock);
			current_config = loaded;
			k_spin_unlock(&config_lock, key);
		} else {
			LOG_ERR("Invalid screen config values");
		}

		return 0;
	}

	if (settings_name_steq(name, "page", &next) && !next) {
		uint8_t loaded;

		if (len != sizeof(loaded)) {
			LOG_ERR("Invalid screen page size: %d", len);
			return -EINVAL;
		}

		int ret = read_cb(cb_arg, &loaded, sizeof(loaded));
		if (ret < 0) {
			LOG_ERR("Failed reading screen page: %d", ret);
			return ret;
		}

		if (loaded < APP_SCREEN_PAGE_COUNT) {
			k_spinlock_key_t key = k_spin_lock(&config_lock);
			current_page = loaded;
			k_spin_unlock(&config_lock, key);
		} else {
			LOG_ERR("Invalid screen page: %d", loaded);
		}

		return 0;
	}

	if (settings_name_steq(name, "language", &next) && !next) {
		uint8_t loaded;

		if (len != sizeof(loaded)) {
			LOG_ERR("Invalid screen language size: %d", len);
			return 0;
		}

		int ret = read_cb(cb_arg, &loaded, sizeof(loaded));
		if (ret < 0) {
			LOG_ERR("Failed reading screen language: %d", ret);
			return 0;
		}

		if (loaded < APP_SCREEN_LANGUAGE_COUNT) {
			k_spinlock_key_t key = k_spin_lock(&config_lock);
			current_language = loaded;
			k_spin_unlock(&config_lock, key);
		} else {
			LOG_ERR("Invalid screen language: %d", loaded);
		}

		return 0;
	}

	return -ENOENT;
}

static int screen_config_init(const struct device *dev)
{
	ARG_UNUSED(dev);

	int ret = settings_subsys_init();
	if (ret != 0) {
		LOG_ERR("Failed to initialize settings subsystem: %d", ret);
		return ret;
	}

	ret = settings_load_subtree_direct(SCREEN_SETTINGS_SUBTREE, screen_settings_load_cb,
					   NULL);
	if (ret != 0) {
		LOG_ERR("Failed to load screen settings: %d", ret);
	}

	return 0;
}

SYS_INIT(screen_config_init, APPLICATION, 85);
