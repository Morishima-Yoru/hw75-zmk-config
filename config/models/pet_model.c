/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/pet_model.h>

#define PET_EXCITED_HEAT 40.0f
#define PET_SLEEP_AFTER_MS 10000
#define PET_HEART_MS 1000
#define PET_BLINK_MS 250

void pet_model_reset(struct pet_model *m, int64_t now_ms)
{
	typing_heat_reset(&m->heat, now_ms);
	m->last_activity_ms = now_ms;
	m->heart_until_ms = 0;
	m->blink_until_ms = 0;
	m->next_blink_ms = now_ms + 3500;
}

int pet_model_tick(struct pet_model *m, int64_t now_ms, uint16_t half_life_ms, uint32_t keys,
		   bool pet_request)
{
	enum typing_heat_result result = typing_heat_update(&m->heat, now_ms, half_life_ms, keys);

	if (result == TYPING_HEAT_NO_CHANGE) {
		return -1;
	}

	if (keys > 0) {
		m->last_activity_ms = now_ms;
	}

	if (pet_request) {
		m->heart_until_ms = now_ms + PET_HEART_MS;
		m->last_activity_ms = now_ms;
	}

	float heat = typing_heat_value(&m->heat);
	int frame;

	if (now_ms < m->heart_until_ms) {
		frame = ((now_ms / 200) % 2) ? PET_FRAME_LOVE_1 : PET_FRAME_LOVE_0;
	} else if (heat >= PET_EXCITED_HEAT) {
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
	return typing_heat_last_update_ms(&m->heat);
}

float pet_model_heat(const struct pet_model *m)
{
	return typing_heat_value(&m->heat);
}
