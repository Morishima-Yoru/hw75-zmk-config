/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/key_press_model.h>

#include "test.h"

static void test_init(void)
{
	struct key_press_state state = {
		.pressed = true,
		.long_fired = true,
	};

	key_press_model_init(&state);
	CHECK(!state.pressed);
	CHECK(!state.long_fired);

	/* NULL is a safe no-op. */
	key_press_model_init(NULL);
}

static void test_press_schedules_long(void)
{
	struct key_press_state state;

	key_press_model_init(&state);

	CHECK_EQ(key_press_model_pressed(&state), KEY_PRESS_RESULT_SCHEDULE_LONG);
	CHECK(state.pressed);
	CHECK(!state.long_fired);

	/* NULL returns NONE. */
	CHECK_EQ(key_press_model_pressed(NULL), KEY_PRESS_RESULT_NONE);
}

static void test_timeout_fires_once(void)
{
	struct key_press_state state;

	key_press_model_init(&state);
	CHECK_EQ(key_press_model_pressed(&state), KEY_PRESS_RESULT_SCHEDULE_LONG);

	CHECK_EQ(key_press_model_timeout(&state), KEY_PRESS_RESULT_LONG_FIRED);
	CHECK(state.pressed);
	CHECK(state.long_fired);

	/* A second timeout for the same press does nothing. */
	CHECK_EQ(key_press_model_timeout(&state), KEY_PRESS_RESULT_NONE);
	CHECK(state.pressed);
	CHECK(state.long_fired);

	CHECK_EQ(key_press_model_timeout(NULL), KEY_PRESS_RESULT_NONE);
}

static void test_short_tap(void)
{
	struct key_press_state state;

	key_press_model_init(&state);
	CHECK_EQ(key_press_model_pressed(&state), KEY_PRESS_RESULT_SCHEDULE_LONG);

	CHECK_EQ(key_press_model_released(&state), KEY_PRESS_RESULT_SHORT_TAP);
	CHECK(!state.pressed);
	CHECK(!state.long_fired);

	/* A repeated release without a new press is ignored. */
	CHECK_EQ(key_press_model_released(&state), KEY_PRESS_RESULT_NONE);
	CHECK(!state.pressed);
	CHECK(!state.long_fired);
}

static void test_long_release(void)
{
	struct key_press_state state;

	key_press_model_init(&state);
	CHECK_EQ(key_press_model_pressed(&state), KEY_PRESS_RESULT_SCHEDULE_LONG);
	CHECK_EQ(key_press_model_timeout(&state), KEY_PRESS_RESULT_LONG_FIRED);

	CHECK_EQ(key_press_model_released(&state), KEY_PRESS_RESULT_LONG_RELEASED);
	CHECK(!state.pressed);
	CHECK(!state.long_fired);

	/* Release after long: subsequent release is ignored. */
	CHECK_EQ(key_press_model_released(&state), KEY_PRESS_RESULT_NONE);
}

static void test_release_without_press(void)
{
	struct key_press_state state;

	key_press_model_init(&state);

	CHECK_EQ(key_press_model_released(&state), KEY_PRESS_RESULT_NONE);
	CHECK(!state.pressed);
	CHECK(!state.long_fired);

	/* State was not left pressed: a later timeout must not fire. */
	CHECK_EQ(key_press_model_timeout(&state), KEY_PRESS_RESULT_NONE);
	CHECK(!state.long_fired);

	CHECK_EQ(key_press_model_released(NULL), KEY_PRESS_RESULT_NONE);
}

static void test_timeout_after_release(void)
{
	struct key_press_state state;

	key_press_model_init(&state);
	CHECK_EQ(key_press_model_pressed(&state), KEY_PRESS_RESULT_SCHEDULE_LONG);
	CHECK_EQ(key_press_model_released(&state), KEY_PRESS_RESULT_SHORT_TAP);

	/* A stale timer that fires after release is ignored. */
	CHECK_EQ(key_press_model_timeout(&state), KEY_PRESS_RESULT_NONE);
	CHECK(!state.pressed);
	CHECK(!state.long_fired);
}

static void test_repeated_press_resets_long(void)
{
	struct key_press_state state;

	key_press_model_init(&state);
	CHECK_EQ(key_press_model_pressed(&state), KEY_PRESS_RESULT_SCHEDULE_LONG);
	CHECK_EQ(key_press_model_timeout(&state), KEY_PRESS_RESULT_LONG_FIRED);

	/* Pressing again while held resets the long-fired guard. */
	CHECK_EQ(key_press_model_pressed(&state), KEY_PRESS_RESULT_SCHEDULE_LONG);
	CHECK(state.pressed);
	CHECK(!state.long_fired);

	/* One timeout fires again after the reset, then no more. */
	CHECK_EQ(key_press_model_timeout(&state), KEY_PRESS_RESULT_LONG_FIRED);
	CHECK_EQ(key_press_model_timeout(&state), KEY_PRESS_RESULT_NONE);
	CHECK(state.pressed);
	CHECK(state.long_fired);
}

static void test_press_after_release(void)
{
	struct key_press_state state;

	key_press_model_init(&state);
	CHECK_EQ(key_press_model_pressed(&state), KEY_PRESS_RESULT_SCHEDULE_LONG);
	CHECK_EQ(key_press_model_released(&state), KEY_PRESS_RESULT_SHORT_TAP);

	/* A new press after release schedules the long timer again. */
	CHECK_EQ(key_press_model_pressed(&state), KEY_PRESS_RESULT_SCHEDULE_LONG);
	CHECK(state.pressed);
	CHECK(!state.long_fired);
	CHECK_EQ(key_press_model_timeout(&state), KEY_PRESS_RESULT_LONG_FIRED);
	CHECK_EQ(key_press_model_released(&state), KEY_PRESS_RESULT_LONG_RELEASED);

	/* And after a long press release, a new press short-taps. */
	CHECK_EQ(key_press_model_pressed(&state), KEY_PRESS_RESULT_SCHEDULE_LONG);
	CHECK_EQ(key_press_model_released(&state), KEY_PRESS_RESULT_SHORT_TAP);
}

int main(void)
{
	test_init();
	test_press_schedules_long();
	test_timeout_fires_once();
	test_short_tap();
	test_long_release();
	test_release_without_press();
	test_timeout_after_release();
	test_repeated_press_resets_long();
	test_press_after_release();

	TEST_RETURN();
}
