/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/typing_heat.h>

#include <math.h>

void typing_heat_reset(struct typing_heat *h, int64_t now_ms)
{
	h->value = 0.0f;
	h->last_update_ms = now_ms;
}

void typing_heat_snap_below(struct typing_heat *h, float threshold)
{
	if (h->value < threshold) {
		h->value = 0.0f;
	}
}

uint32_t typing_heat_effective_half_life(uint16_t half_life_ms)
{
	return half_life_ms < 1 ? 1U : half_life_ms;
}

float typing_heat_decay_factor(int64_t dt_ms, uint32_t half_life_ms)
{
	return exp2f(-(float)dt_ms / (float)half_life_ms);
}

enum typing_heat_result typing_heat_update(struct typing_heat *h, int64_t now_ms,
					   uint16_t half_life_ms, uint32_t keys)
{
	int64_t dt = now_ms - h->last_update_ms;
	enum typing_heat_result result = TYPING_HEAT_UPDATED;

	if (dt <= 0) {
		return TYPING_HEAT_NO_CHANGE;
	}

	if (dt > TYPING_HEAT_RESET_GAP_MS) {
		h->value = 0.0f;
		result = TYPING_HEAT_RESET;
	} else {
		uint32_t half_life = typing_heat_effective_half_life(half_life_ms);

		h->value *= typing_heat_decay_factor(dt, half_life);
	}

	h->last_update_ms = now_ms;

	if (keys > 0) {
		h->value += TYPING_HEAT_PER_KEY * (float)keys;
		if (h->value > TYPING_HEAT_MAX) {
			h->value = TYPING_HEAT_MAX;
		}
	}

	return result;
}

float typing_heat_value(const struct typing_heat *h)
{
	return h->value;
}

int64_t typing_heat_last_update_ms(const struct typing_heat *h)
{
	return h->last_update_ms;
}
