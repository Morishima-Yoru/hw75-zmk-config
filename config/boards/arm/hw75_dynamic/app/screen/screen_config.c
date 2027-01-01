/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_config.h>
#include <app/screen_config_model.h>
#include <app/screen_pages.h>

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
static struct screen_pages current_pages = {
	.order = { APP_SCREEN_PAGE_FUNCTIONS, APP_SCREEN_PAGE_VU, APP_SCREEN_PAGE_PET },
	.disabled = { 0 },
};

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

	next = screen_config_model_clamp(cfg);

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
	if (!screen_config_model_page_valid(page)) {
		return -EINVAL;
	}

	k_spinlock_key_t key = k_spin_lock(&config_lock);
	if (!screen_pages_is_enabled(&current_pages, page)) {
		k_spin_unlock(&config_lock, key);
		return -EINVAL;
	}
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

void screen_config_pages_get(struct screen_pages *out)
{
	k_spinlock_key_t key = k_spin_lock(&config_lock);

	*out = current_pages;

	k_spin_unlock(&config_lock, key);
}

void screen_config_page_order_get(uint8_t *order)
{
	k_spinlock_key_t key = k_spin_lock(&config_lock);

	memcpy(order, current_pages.order, sizeof(current_pages.order));

	k_spin_unlock(&config_lock, key);
}

uint8_t screen_config_page_disabled_get(uint8_t *disabled)
{
	uint8_t count = 0;
	k_spinlock_key_t key = k_spin_lock(&config_lock);

	for (uint8_t page = 0; page < APP_SCREEN_PAGE_COUNT; page++) {
		if (current_pages.disabled[page]) {
			disabled[count++] = page;
		}
	}

	k_spin_unlock(&config_lock, key);
	return count;
}

bool screen_config_page_is_enabled(uint8_t page)
{
	struct screen_pages pages;
	k_spinlock_key_t key = k_spin_lock(&config_lock);

	pages = current_pages;

	k_spin_unlock(&config_lock, key);
	return screen_pages_is_enabled(&pages, page);
}

int screen_config_pages_validate(const uint8_t *order, uint8_t order_count,
				 const uint8_t *disabled, uint8_t disabled_count)
{
	struct screen_pages pages;

	return screen_pages_build(order, order_count, disabled, disabled_count, &pages);
}

int screen_config_pages_set(const uint8_t *order, uint8_t order_count,
			    const uint8_t *disabled, uint8_t disabled_count)
{
	struct screen_pages next;
	int ret;

	ret = screen_pages_build(order, order_count, disabled, disabled_count, &next);
	if (ret != 0) {
		return ret;
	}

	k_spinlock_key_t key = k_spin_lock(&config_lock);
	bool pages_changed = memcmp(&current_pages, &next, sizeof(next)) != 0;
	uint8_t next_page = screen_config_model_effective_page(&next, current_page);
	bool page_changed = next_page != current_page;
	if (page_changed) {
		current_page = next_page;
	}
	if (pages_changed) {
		current_pages = next;
	}
	k_spin_unlock(&config_lock, key);

	if (pages_changed) {
		ret = settings_save_one(SCREEN_SETTINGS_SUBTREE "/pages", &next,
					sizeof(next));
		if (ret != 0) {
			LOG_ERR("Failed saving screen pages: %d", ret);
			return ret;
		}
	}

	if (page_changed) {
		ret = settings_save_one(SCREEN_SETTINGS_SUBTREE "/page", &next_page,
					sizeof(next_page));
		if (ret != 0) {
			LOG_ERR("Failed saving screen page: %d", ret);
			return ret;
		}
	}

	return 0;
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
	if (!screen_config_model_language_valid(language)) {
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
		struct app_screen_config decoded;

		if (len != sizeof(loaded)) {
			LOG_ERR("Invalid screen config size: %d", len);
			return 0;
		}

		int ret = read_cb(cb_arg, &loaded, sizeof(loaded));
		if (ret < 0) {
			LOG_ERR("Failed reading screen config: %d", ret);
			return 0;
		}

		if (screen_config_model_decode_config(&loaded, len, &decoded)) {
			k_spinlock_key_t key = k_spin_lock(&config_lock);
			current_config = decoded;
			k_spin_unlock(&config_lock, key);
		} else {
			LOG_ERR("Invalid screen config values");
		}

		return 0;
	}

	if (settings_name_steq(name, "page", &next) && !next) {
		uint8_t loaded;
		uint8_t decoded;

		if (len != sizeof(loaded)) {
			LOG_ERR("Invalid screen page size: %d", len);
			return 0;
		}

		int ret = read_cb(cb_arg, &loaded, sizeof(loaded));
		if (ret < 0) {
			LOG_ERR("Failed reading screen page: %d", ret);
			return 0;
		}

		if (screen_config_model_decode_page(&loaded, len, &decoded)) {
			k_spinlock_key_t key = k_spin_lock(&config_lock);
			current_page = decoded;
			k_spin_unlock(&config_lock, key);
		} else {
			LOG_ERR("Invalid screen page: %d", loaded);
		}

		return 0;
	}

	if (settings_name_steq(name, "language", &next) && !next) {
		uint8_t loaded;
		uint8_t decoded;

		if (len != sizeof(loaded)) {
			LOG_ERR("Invalid screen language size: %d", len);
			return 0;
		}

		int ret = read_cb(cb_arg, &loaded, sizeof(loaded));
		if (ret < 0) {
			LOG_ERR("Failed reading screen language: %d", ret);
			return 0;
		}

		if (screen_config_model_decode_language(&loaded, len, &decoded)) {
			k_spinlock_key_t key = k_spin_lock(&config_lock);
			current_language = decoded;
			k_spin_unlock(&config_lock, key);
		} else {
			LOG_ERR("Invalid screen language: %d", loaded);
		}

		return 0;
	}

	if (settings_name_steq(name, "pages", &next) && !next) {
		struct screen_pages loaded_pages;
		struct screen_pages decoded_pages;

		if (len != sizeof(loaded_pages)) {
			LOG_ERR("Invalid screen pages size: %d", len);
			return 0;
		}

		int ret = read_cb(cb_arg, &loaded_pages, sizeof(loaded_pages));
		if (ret < 0) {
			LOG_ERR("Failed reading screen pages: %d", ret);
			return 0;
		}

		if (screen_config_model_decode_pages(&loaded_pages, len, &decoded_pages)) {
			k_spinlock_key_t key = k_spin_lock(&config_lock);
			current_pages = decoded_pages;
			k_spin_unlock(&config_lock, key);
		} else {
			LOG_ERR("Invalid screen pages layout");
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

	k_spinlock_key_t key = k_spin_lock(&config_lock);
	uint8_t fixed_page = screen_config_model_effective_page(&current_pages,
								current_page);
	bool page_invalid = fixed_page != current_page;
	if (page_invalid) {
		current_page = fixed_page;
	}
	k_spin_unlock(&config_lock, key);

	if (page_invalid) {
		ret = settings_save_one(SCREEN_SETTINGS_SUBTREE "/page", &fixed_page,
					sizeof(fixed_page));
		if (ret != 0) {
			LOG_ERR("Failed saving corrected screen page: %d", ret);
		}
	}

	return 0;
}

SYS_INIT(screen_config_init, APPLICATION, 85);
