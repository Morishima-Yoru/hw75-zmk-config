/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_config_model.h>

#include <string.h>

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

struct app_screen_config screen_config_model_clamp(const struct app_screen_config *cfg)
{
	struct app_screen_config out;

	out.long_press_ms = clamp_u16(cfg->long_press_ms, APP_SCREEN_LONG_PRESS_MS_MIN,
				      APP_SCREEN_LONG_PRESS_MS_MAX);
	out.heat_half_life_ms =
		clamp_u16(cfg->heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_MIN,
			  APP_SCREEN_HEAT_HALF_LIFE_MS_MAX);
	out.wpm_window_s = clamp_u16(cfg->wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MIN,
				     APP_SCREEN_WPM_WINDOW_S_MAX);

	return out;
}

bool screen_config_model_config_valid(const struct app_screen_config *cfg)
{
	if (cfg == NULL) {
		return false;
	}

	return cfg->long_press_ms >= APP_SCREEN_LONG_PRESS_MS_MIN &&
	       cfg->long_press_ms <= APP_SCREEN_LONG_PRESS_MS_MAX &&
	       cfg->heat_half_life_ms >= APP_SCREEN_HEAT_HALF_LIFE_MS_MIN &&
	       cfg->heat_half_life_ms <= APP_SCREEN_HEAT_HALF_LIFE_MS_MAX &&
	       cfg->wpm_window_s >= APP_SCREEN_WPM_WINDOW_S_MIN &&
	       cfg->wpm_window_s <= APP_SCREEN_WPM_WINDOW_S_MAX;
}

bool screen_config_model_page_valid(uint8_t page)
{
	return page < APP_SCREEN_PAGE_COUNT;
}

bool screen_config_model_language_valid(uint8_t language)
{
	return language < APP_SCREEN_LANGUAGE_COUNT;
}

bool screen_config_model_decode_config(const void *data, size_t len,
				       struct app_screen_config *out)
{
	struct app_screen_config cfg;

	if (data == NULL || out == NULL || len != sizeof(cfg)) {
		return false;
	}

	memcpy(&cfg, data, sizeof(cfg));
	if (!screen_config_model_config_valid(&cfg)) {
		return false;
	}

	*out = cfg;
	return true;
}

bool screen_config_model_decode_page(const void *data, size_t len, uint8_t *out)
{
	uint8_t page;

	if (data == NULL || out == NULL || len != sizeof(page)) {
		return false;
	}

	memcpy(&page, data, sizeof(page));
	if (!screen_config_model_page_valid(page)) {
		return false;
	}

	*out = page;
	return true;
}

bool screen_config_model_decode_language(const void *data, size_t len, uint8_t *out)
{
	uint8_t language;

	if (data == NULL || out == NULL || len != sizeof(language)) {
		return false;
	}

	memcpy(&language, data, sizeof(language));
	if (!screen_config_model_language_valid(language)) {
		return false;
	}

	*out = language;
	return true;
}

bool screen_config_model_decode_pages(const void *data, size_t len, struct screen_pages *out)
{
	struct screen_pages pages;

	if (data == NULL || out == NULL || len != sizeof(pages)) {
		return false;
	}

	memcpy(&pages, data, sizeof(pages));
	if (!screen_pages_valid(&pages)) {
		return false;
	}

	*out = pages;
	return true;
}

uint8_t screen_config_model_effective_page(const struct screen_pages *pages, uint8_t current)
{
	if (pages == NULL) {
		return APP_SCREEN_PAGE_FUNCTIONS;
	}

	if (screen_pages_is_enabled(pages, current)) {
		return current;
	}

	return screen_pages_first_enabled(pages);
}

static bool config_value_valid(uint32_t value, uint32_t min, uint32_t max)
{
	return value >= min && value <= max;
}

bool screen_config_model_apply_update(const struct screen_config_request *req,
				      const struct app_screen_config *current,
				      const struct screen_pages *current_pages,
				      struct screen_config_model_update *out)
{
	struct screen_config_model_update update;
	uint8_t order[APP_SCREEN_PAGE_COUNT];
	uint8_t disabled[APP_SCREEN_PAGE_COUNT];
	uint8_t disabled_count = 0;
	bool layout_changed = false;

	if (req == NULL || current == NULL || current_pages == NULL || out == NULL) {
		return false;
	}

	memset(&update, 0, sizeof(update));
	update.config = *current;

	if (req->has_long_press_ms) {
		if (!config_value_valid(req->long_press_ms, APP_SCREEN_LONG_PRESS_MS_MIN,
					APP_SCREEN_LONG_PRESS_MS_MAX)) {
			return false;
		}
		update.config.long_press_ms = (uint16_t)req->long_press_ms;
		update.config_changed = true;
	}

	if (req->has_heat_half_life_ms) {
		if (!config_value_valid(req->heat_half_life_ms,
					APP_SCREEN_HEAT_HALF_LIFE_MS_MIN,
					APP_SCREEN_HEAT_HALF_LIFE_MS_MAX)) {
			return false;
		}
		update.config.heat_half_life_ms = (uint16_t)req->heat_half_life_ms;
		update.config_changed = true;
	}

	if (req->has_wpm_window_s) {
		if (!config_value_valid(req->wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MIN,
					APP_SCREEN_WPM_WINDOW_S_MAX)) {
			return false;
		}
		update.config.wpm_window_s = (uint16_t)req->wpm_window_s;
		update.config_changed = true;
	}

	if (req->has_page && req->page >= APP_SCREEN_PAGE_COUNT) {
		return false;
	}

	if (req->has_language && req->language >= APP_SCREEN_LANGUAGE_COUNT) {
		return false;
	}

	memcpy(order, current_pages->order, sizeof(order));
	for (uint8_t page = 0; page < APP_SCREEN_PAGE_COUNT; page++) {
		if (current_pages->disabled[page]) {
			disabled[disabled_count++] = page;
		}
	}

	if (req->page_order_count != 0 || req->page_disabled_count != 0) {
		if (req->page_order_count > APP_SCREEN_PAGE_COUNT ||
		    req->page_disabled_count > APP_SCREEN_PAGE_COUNT) {
			return false;
		}

		if (req->page_order_count != 0) {
			if (req->page_order_count != APP_SCREEN_PAGE_COUNT) {
				return false;
			}
			for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
				if (req->page_order[i] >= APP_SCREEN_PAGE_COUNT) {
					return false;
				}
				order[i] = (uint8_t)req->page_order[i];
			}
		}

		disabled_count = (uint8_t)req->page_disabled_count;
		for (uint8_t i = 0; i < disabled_count; i++) {
			if (req->page_disabled[i] >= APP_SCREEN_PAGE_COUNT) {
				return false;
			}
			disabled[i] = (uint8_t)req->page_disabled[i];
		}

		struct screen_pages pages;

		if (screen_pages_build(order, APP_SCREEN_PAGE_COUNT, disabled, disabled_count,
				       &pages) != 0) {
			return false;
		}

		layout_changed = true;
	}

	if (req->has_page) {
		uint8_t requested = (uint8_t)req->page;

		for (uint8_t i = 0; i < disabled_count; i++) {
			if (disabled[i] == requested) {
				return false;
			}
		}
	}

	update.layout_changed = layout_changed;
	memcpy(update.page_order, order, sizeof(update.page_order));
	for (uint8_t i = 0; i < disabled_count; i++) {
		update.page_disabled[i] = disabled[i];
	}
	update.page_disabled_count = disabled_count;

	update.has_page = req->has_page;
	if (req->has_page) {
		update.page = (uint8_t)req->page;
	}

	update.has_language = req->has_language;
	if (req->has_language) {
		update.language = (uint8_t)req->language;
	}

	*out = update;
	return true;
}
