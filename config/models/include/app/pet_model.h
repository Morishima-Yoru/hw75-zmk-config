/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <app/typing_heat.h>

enum pet_cat_frame {
	PET_FRAME_IDLE = 0,
	PET_FRAME_BLINK,
	PET_FRAME_EXCITED_0,
	PET_FRAME_EXCITED_1,
	PET_FRAME_SLEEP_0,
	PET_FRAME_SLEEP_1,
	PET_FRAME_LOVE_0,
	PET_FRAME_LOVE_1,
};

struct pet_model {
	struct typing_heat heat;
	int64_t last_activity_ms;
	int64_t heart_until_ms;
	int64_t blink_until_ms;
	int64_t next_blink_ms;
};

void pet_model_reset(struct pet_model *m, int64_t now_ms);
int pet_model_tick(struct pet_model *m, int64_t now_ms, uint16_t half_life_ms, uint32_t keys,
		   bool pet_request);
int64_t pet_model_last_update_ms(const struct pet_model *m);
float pet_model_heat(const struct pet_model *m);
