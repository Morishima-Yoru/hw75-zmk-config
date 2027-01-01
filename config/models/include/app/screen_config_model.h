/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <app/screen_config.h>
#include <app/screen_pages.h>

struct screen_config_request {
	bool has_long_press_ms;
	uint32_t long_press_ms;
	bool has_heat_half_life_ms;
	uint32_t heat_half_life_ms;
	bool has_wpm_window_s;
	uint32_t wpm_window_s;
	bool has_page;
	uint32_t page;
	bool has_language;
	uint32_t language;
	uint32_t page_order_count;
	uint32_t page_order[APP_SCREEN_PAGE_COUNT];
	uint32_t page_disabled_count;
	uint32_t page_disabled[APP_SCREEN_PAGE_COUNT];
};

struct screen_config_model_update {
	bool config_changed;
	struct app_screen_config config;
	bool layout_changed;
	uint8_t page_order[APP_SCREEN_PAGE_COUNT];
	uint8_t page_disabled[APP_SCREEN_PAGE_COUNT];
	uint8_t page_disabled_count;
	bool has_page;
	uint8_t page;
	bool has_language;
	uint8_t language;
};

struct app_screen_config screen_config_model_clamp(const struct app_screen_config *cfg);
bool screen_config_model_config_valid(const struct app_screen_config *cfg);
bool screen_config_model_page_valid(uint8_t page);
bool screen_config_model_language_valid(uint8_t language);

/*
 * Decode persisted settings records. Returns true and writes *out only when
 * the record size is exact and the decoded value is valid.
 */
bool screen_config_model_decode_config(const void *data, size_t len,
				       struct app_screen_config *out);
bool screen_config_model_decode_page(const void *data, size_t len, uint8_t *out);
bool screen_config_model_decode_language(const void *data, size_t len, uint8_t *out);
bool screen_config_model_decode_pages(const void *data, size_t len,
				      struct screen_pages *out);

uint8_t screen_config_model_effective_page(const struct screen_pages *pages, uint8_t current);

/*
 * Validate a requested update against the current state and compute the
 * effective changes. Returns false without writing *out when any requested
 * value or page layout is invalid.
 */
bool screen_config_model_apply_update(const struct screen_config_request *req,
				      const struct app_screen_config *current,
				      const struct screen_pages *current_pages,
				      struct screen_config_model_update *out);
