/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <stddef.h>
#include <string.h>

#include <app/key_press_model.h>

void key_press_model_init(struct key_press_state *state)
{
	if (state == NULL) {
		return;
	}

	memset(state, 0, sizeof(*state));
}

enum key_press_result key_press_model_pressed(struct key_press_state *state)
{
	if (state == NULL) {
		return KEY_PRESS_RESULT_NONE;
	}

	state->pressed = true;
	state->long_fired = false;

	return KEY_PRESS_RESULT_SCHEDULE_LONG;
}

enum key_press_result key_press_model_released(struct key_press_state *state)
{
	if (state == NULL) {
		return KEY_PRESS_RESULT_NONE;
	}

	if (!state->pressed) {
		return KEY_PRESS_RESULT_NONE;
	}

	bool long_fired = state->long_fired;

	state->pressed = false;
	state->long_fired = false;

	return long_fired ? KEY_PRESS_RESULT_LONG_RELEASED : KEY_PRESS_RESULT_SHORT_TAP;
}

enum key_press_result key_press_model_timeout(struct key_press_state *state)
{
	if (state == NULL) {
		return KEY_PRESS_RESULT_NONE;
	}

	if (state->pressed && !state->long_fired) {
		state->long_fired = true;
		return KEY_PRESS_RESULT_LONG_FIRED;
	}

	return KEY_PRESS_RESULT_NONE;
}
