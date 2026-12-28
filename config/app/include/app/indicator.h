/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

struct indicator_settings {
	bool enable;
	uint8_t brightness;
	uint16_t hue;
	uint8_t saturation;
	uint8_t effect;
};

enum indicator_effect {
	INDICATOR_EFFECT_SOLID = 0,
	INDICATOR_EFFECT_BREATHE = 1,
	INDICATOR_EFFECT_SPECTRUM = 2,
	INDICATOR_EFFECT_SWIRL = 3,
};

uint32_t indicator_set_bits(uint32_t bits);

uint32_t indicator_clear_bits(uint32_t bits);

void indicator_set_enable(bool enable);
void indicator_set_brightness(uint8_t brightness);
void indicator_set_hue(uint16_t hue);
void indicator_set_saturation(uint8_t saturation);
void indicator_set_effect(uint8_t effect);
const struct indicator_settings *indicator_get_settings(void);
