/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>

#define TYPING_HEAT_PER_KEY 12.0f
#define TYPING_HEAT_MAX 100.0f
#define TYPING_HEAT_RESET_GAP_MS 500

struct typing_heat {
	float value;
	int64_t last_update_ms;
};

enum typing_heat_result {
	TYPING_HEAT_NO_CHANGE = 0,
	TYPING_HEAT_UPDATED,
	TYPING_HEAT_RESET,
};

void typing_heat_reset(struct typing_heat *h, int64_t now_ms);
void typing_heat_snap_below(struct typing_heat *h, float threshold);
enum typing_heat_result typing_heat_update(struct typing_heat *h, int64_t now_ms,
					   uint16_t half_life_ms, uint32_t keys);
uint32_t typing_heat_effective_half_life(uint16_t half_life_ms);
float typing_heat_decay_factor(int64_t dt_ms, uint32_t half_life_ms);
float typing_heat_value(const struct typing_heat *h);
int64_t typing_heat_last_update_ms(const struct typing_heat *h);
