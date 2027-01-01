/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/pet_model.h>

#include <math.h>

#define PET_HEAT_PER_KEY 12.0f
#define PET_HEAT_MAX 100.0f
#define PET_EXCITED_HEAT 40.0f
#define PET_SLEEP_AFTER_MS 10000
#define PET_HEART_MS 1000
#define PET_BLINK_MS 250
#define PET_RESET_GAP_MS 500

void pet_model_reset(struct pet_model *m, int64_t now_ms)
{
	m->heat = 0.0f;
	m->last_update_ms = now_ms;
	m->last_activity_ms = now_ms;
	m->heart_until_ms = 0;
	m->blink_until_ms = 0;
	m->next_blink_ms = now_ms + 3500;
}

int pet_model_tick(struct pet_model *m, int64_t now_ms, uint16_t half_life_ms, uint32_t keys,
		   bool pet_request)
{
	int64_t dt = now_ms - m->last_update_ms;

	if (dt <= 0) {
		return -1;
	}

	if (dt > PET_RESET_GAP_MS) {
		m->heat = 0.0f;
	} else {
		uint32_t half_life = half_life_ms;

		if (half_life < 1) {
			half_life = 1;
		}

		m->heat *= exp2f(-(float)dt / (float)half_life);
	}

	m->last_update_ms = now_ms;

	if (keys > 0) {
		m->heat += PET_HEAT_PER_KEY * (float)keys;
		if (m->heat > PET_HEAT_MAX) {
			m->heat = PET_HEAT_MAX;
		}
		m->last_activity_ms = now_ms;
	}

	if (pet_request) {
		m->heart_until_ms = now_ms + PET_HEART_MS;
		m->last_activity_ms = now_ms;
	}

	int frame;

	if (now_ms < m->heart_until_ms) {
		frame = ((now_ms / 200) % 2) ? PET_FRAME_LOVE_1 : PET_FRAME_LOVE_0;
	} else if (m->heat >= PET_EXCITED_HEAT) {
		frame = ((now_ms / 180) % 2) ? PET_FRAME_EXCITED_1 : PET_FRAME_EXCITED_0;
	} else if (now_ms - m->last_activity_ms >= PET_SLEEP_AFTER_MS) {
		frame = ((now_ms / 600) % 2) ? PET_FRAME_SLEEP_1 : PET_FRAME_SLEEP_0;
	} else {
		if (now_ms >= m->next_blink_ms) {
			m->blink_until_ms = now_ms + PET_BLINK_MS;
			m->next_blink_ms = now_ms + 3500 + ((now_ms / 1000) % 3) * 500;
		}

		if (now_ms < m->blink_until_ms) {
			frame = PET_FRAME_BLINK;
		} else {
			frame = PET_FRAME_IDLE;
		}
	}

	return frame;
}

int64_t pet_model_last_update_ms(const struct pet_model *m)
{
	return m->last_update_ms;
}

float pet_model_heat(const struct pet_model *m)
{
	return m->heat;
}
