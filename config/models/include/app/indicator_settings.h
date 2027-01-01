/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <app/indicator.h>

#define INDICATOR_SETTINGS_VERSION 2

#define INDICATOR_SETTINGS_LEGACY_SIZE 3
#define INDICATOR_SETTINGS_OLD_SIZE 8
#define INDICATOR_SETTINGS_V2_SIZE 10

#define INDICATOR_SETTINGS_DEFAULT_HUE 120
#define INDICATOR_SETTINGS_DEFAULT_SATURATION 100
#define INDICATOR_SETTINGS_DEFAULT_EFFECT INDICATOR_EFFECT_SOLID

#define INDICATOR_SETTINGS_BRIGHTNESS_MAX 255
#define INDICATOR_SETTINGS_HUE_MAX 359
#define INDICATOR_SETTINGS_SATURATION_MAX 100
#define INDICATOR_SETTINGS_EFFECT_MAX INDICATOR_EFFECT_SWIRL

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

enum indicator_settings_decode_result {
	INDICATOR_SETTINGS_DECODE_OK = 0,
	INDICATOR_SETTINGS_DECODE_INVALID_SIZE = 1,
	INDICATOR_SETTINGS_DECODE_UNSUPPORTED_VERSION = 2,
};

struct indicator_settings_update {
	bool has_enable;
	bool enable;
	bool has_brightness;
	uint32_t brightness;
	bool has_hue;
	uint32_t hue;
	bool has_saturation;
	uint32_t saturation;
	bool has_effect;
	uint32_t effect;
};

bool indicator_settings_brightness_valid(uint32_t brightness);
bool indicator_settings_hue_valid(uint32_t hue);
bool indicator_settings_saturation_valid(uint32_t saturation);
bool indicator_settings_effect_valid(uint32_t effect);
bool indicator_settings_update_valid(const struct indicator_settings_update *update);

uint16_t indicator_settings_normalize_hue(uint16_t hue);
uint8_t indicator_settings_normalize_saturation(uint8_t saturation);
uint8_t indicator_settings_normalize_effect(uint8_t effect);
uint8_t indicator_settings_normalize_brightness(uint16_t brightness, uint8_t default_brightness);

enum indicator_settings_decode_result indicator_settings_decode(const uint8_t *data, size_t len,
							       uint8_t default_brightness,
							       struct indicator_settings *out);
