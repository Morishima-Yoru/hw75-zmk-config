/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>

struct key_press_state {
	bool pressed;
	bool long_fired;
};

enum key_press_result {
	KEY_PRESS_RESULT_NONE = 0,
	KEY_PRESS_RESULT_SCHEDULE_LONG,
	KEY_PRESS_RESULT_SHORT_TAP,
	KEY_PRESS_RESULT_LONG_FIRED,
	KEY_PRESS_RESULT_LONG_RELEASED,
};

void key_press_model_init(struct key_press_state *state);
enum key_press_result key_press_model_pressed(struct key_press_state *state);
enum key_press_result key_press_model_released(struct key_press_state *state);
enum key_press_result key_press_model_timeout(struct key_press_state *state);
