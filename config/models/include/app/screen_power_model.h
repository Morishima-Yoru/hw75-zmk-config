/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SCREEN_POWER_MODEL_IDLE_TIMEOUT_MS (2ULL * 60ULL * 60ULL * 1000ULL)

struct screen_power_model {
	bool initialized;
	bool blanked;
	int64_t last_activity_ms;
};

bool screen_power_model_init(struct screen_power_model *m, int64_t now_ms);
bool screen_power_model_note_activity(struct screen_power_model *m, int64_t now_ms, bool *wake);
bool screen_power_model_take_blank(struct screen_power_model *m, int64_t now_ms);
bool screen_power_model_take_wake(struct screen_power_model *m);
