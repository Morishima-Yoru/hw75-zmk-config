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

struct app_screen_pages {
	uint8_t order[APP_SCREEN_PAGE_COUNT];
	uint8_t disabled[APP_SCREEN_PAGE_COUNT];
};

static struct k_spinlock config_lock;
static struct app_screen_config current_config = {
	.long_press_ms = APP_SCREEN_LONG_PRESS_MS_DEFAULT,
	.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_DEFAULT,
	.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_DEFAULT,
};
static uint8_t current_page = APP_SCREEN_PAGE_FUNCTIONS;
static uint8_t current_language = APP_SCREEN_LANGUAGE_DEFAULT;
static struct app_screen_pages current_pages = {
	.order = { APP_SCREEN_PAGE_FUNCTIONS, APP_SCREEN_PAGE_VU, APP_SCREEN_PAGE_PET },
	.disabled = { 0 },
};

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

static bool pages_valid(const struct app_screen_pages *pages)
{
	uint32_t seen = 0;
	uint8_t disabled_count = 0;

	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		uint8_t page = pages->order[i];

		if (page >= APP_SCREEN_PAGE_COUNT || (seen & (1U << page)) != 0) {
			return false;
		}
		seen |= (1U << page);
	}

	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		if (pages->disabled[i] > 1) {
			return false;
		}
		disabled_count += pages->disabled[i];
	}

	return disabled_count < APP_SCREEN_PAGE_COUNT;
}

static int pages_build(const uint8_t *order, uint8_t order_count, const uint8_t *disabled,
		       uint8_t disabled_count, struct app_screen_pages *out)
{
	struct app_screen_pages next;

	if (order == NULL || order_count != APP_SCREEN_PAGE_COUNT ||
	    disabled_count > APP_SCREEN_PAGE_COUNT ||
	    (disabled_count > 0 && disabled == NULL)) {
		return -EINVAL;
	}

	memset(&next, 0, sizeof(next));
	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		if (order[i] >= APP_SCREEN_PAGE_COUNT) {
			return -EINVAL;
		}
		next.order[i] = order[i];
	}

	for (uint8_t i = 0; i < disabled_count; i++) {
		uint8_t page = disabled[i];

		if (page >= APP_SCREEN_PAGE_COUNT || next.disabled[page]) {
			return -EINVAL;
		}
		next.disabled[page] = 1;
	}

	if (!pages_valid(&next)) {
		return -EINVAL;
	}

	*out = next;
	return 0;
}

static uint8_t pages_first_enabled(const struct app_screen_pages *pages)
{
	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		uint8_t page = pages->order[i];

		if (!pages->disabled[page]) {
			return page;
		}
	}
	return APP_SCREEN_PAGE_FUNCTIONS;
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
	if (current_pages.disabled[page]) {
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
	if (page >= APP_SCREEN_PAGE_COUNT) {
		return false;
	}

	k_spinlock_key_t key = k_spin_lock(&config_lock);
	bool enabled = !current_pages.disabled[page];

	k_spin_unlock(&config_lock, key);
	return enabled;
}

int screen_config_pages_validate(const uint8_t *order, uint8_t order_count,
				 const uint8_t *disabled, uint8_t disabled_count)
{
	struct app_screen_pages pages;

	return pages_build(order, order_count, disabled, disabled_count, &pages);
}

int screen_config_pages_set(const uint8_t *order, uint8_t order_count,
			    const uint8_t *disabled, uint8_t disabled_count)
{
	struct app_screen_pages next;
	int ret;

	ret = pages_build(order, order_count, disabled, disabled_count, &next);
	if (ret != 0) {
		return ret;
	}

	k_spinlock_key_t key = k_spin_lock(&config_lock);
	bool pages_changed = memcmp(&current_pages, &next, sizeof(next)) != 0;
	uint8_t next_page = current_page;

	if (current_page >= APP_SCREEN_PAGE_COUNT || next.disabled[current_page]) {
		next_page = pages_first_enabled(&next);
	}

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
			return 0;
		}

		int ret = read_cb(cb_arg, &loaded, sizeof(loaded));
		if (ret < 0) {
			LOG_ERR("Failed reading screen config: %d", ret);
			return 0;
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
			return 0;
		}

		int ret = read_cb(cb_arg, &loaded, sizeof(loaded));
		if (ret < 0) {
			LOG_ERR("Failed reading screen page: %d", ret);
			return 0;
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

	if (settings_name_steq(name, "pages", &next) && !next) {
		struct app_screen_pages loaded_pages;

		if (len != sizeof(loaded_pages)) {
			LOG_ERR("Invalid screen pages size: %d", len);
			return 0;
		}

		int ret = read_cb(cb_arg, &loaded_pages, sizeof(loaded_pages));
		if (ret < 0) {
			LOG_ERR("Failed reading screen pages: %d", ret);
			return 0;
		}

		if (pages_valid(&loaded_pages)) {
			k_spinlock_key_t key = k_spin_lock(&config_lock);
			current_pages = loaded_pages;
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
	bool page_invalid = current_page >= APP_SCREEN_PAGE_COUNT ||
			    current_pages.disabled[current_page];
	uint8_t fixed_page = page_invalid ? pages_first_enabled(&current_pages) : current_page;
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
