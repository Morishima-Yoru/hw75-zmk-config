/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

struct screen_pages;

enum app_screen_page {
	APP_SCREEN_PAGE_FUNCTIONS = 0,
	APP_SCREEN_PAGE_VU,
	APP_SCREEN_PAGE_PET,
	APP_SCREEN_PAGE_COUNT,
};

#define APP_SCREEN_LONG_PRESS_MS_MIN 200U
#define APP_SCREEN_LONG_PRESS_MS_MAX 2000U
#define APP_SCREEN_LONG_PRESS_MS_STEP 50U
#define APP_SCREEN_LONG_PRESS_MS_DEFAULT 500U

#define APP_SCREEN_HEAT_HALF_LIFE_MS_MIN 100U
#define APP_SCREEN_HEAT_HALF_LIFE_MS_MAX 2000U
#define APP_SCREEN_HEAT_HALF_LIFE_MS_STEP 50U
#define APP_SCREEN_HEAT_HALF_LIFE_MS_DEFAULT 400U

#define APP_SCREEN_WPM_WINDOW_S_MIN 1U
#define APP_SCREEN_WPM_WINDOW_S_MAX 10U
#define APP_SCREEN_WPM_WINDOW_S_STEP 1U
#define APP_SCREEN_WPM_WINDOW_S_DEFAULT 5U

enum app_screen_language {
	APP_SCREEN_LANGUAGE_EN = 0,
	APP_SCREEN_LANGUAGE_ZH_HANT,
	APP_SCREEN_LANGUAGE_ZH_HANS,
	APP_SCREEN_LANGUAGE_COUNT,
};

#define APP_SCREEN_LANGUAGE_DEFAULT APP_SCREEN_LANGUAGE_EN

struct app_screen_config {
	uint16_t long_press_ms;
	uint16_t heat_half_life_ms;
	uint16_t wpm_window_s;
};

struct app_screen_config screen_config_get(void);
uint16_t screen_config_long_press_ms(void);
uint16_t screen_config_heat_half_life_ms(void);
uint16_t screen_config_wpm_window_s(void);
int screen_config_set(const struct app_screen_config *cfg);

uint8_t screen_config_page_get(void);
int screen_config_page_set(uint8_t page);

void screen_config_pages_get(struct screen_pages *out);
void screen_config_page_order_get(uint8_t *order);
uint8_t screen_config_page_disabled_get(uint8_t *disabled);
bool screen_config_page_is_enabled(uint8_t page);
int screen_config_pages_validate(const uint8_t *order, uint8_t order_count,
				 const uint8_t *disabled, uint8_t disabled_count);
int screen_config_pages_set(const uint8_t *order, uint8_t order_count,
			    const uint8_t *disabled, uint8_t disabled_count);

uint8_t screen_config_language_get(void);
int screen_config_language_set(uint8_t language);
