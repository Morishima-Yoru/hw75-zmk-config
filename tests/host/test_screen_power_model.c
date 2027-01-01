/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_power_model.h>

#include "test.h"

#define TIMEOUT_MS ((int64_t)SCREEN_POWER_MODEL_IDLE_TIMEOUT_MS)

static void test_timeout_constant(void)
{
	/* Two hours in milliseconds. */
	CHECK_EQ(SCREEN_POWER_MODEL_IDLE_TIMEOUT_MS, 7200000);
	CHECK_EQ(SCREEN_POWER_MODEL_IDLE_TIMEOUT_MS, 2 * 60 * 60 * 1000);
}

static void test_init_sets_state_once(void)
{
	struct screen_power_model m = { 0 };

	CHECK_EQ(screen_power_model_init(&m, 1000), true);
	CHECK_EQ(m.initialized, true);
	CHECK_EQ(m.blanked, false);
	CHECK_EQ(m.last_activity_ms, 1000);

	/* Second init is a no-op and keeps the original timestamp. */
	CHECK_EQ(screen_power_model_init(&m, 5000), false);
	CHECK_EQ(m.initialized, true);
	CHECK_EQ(m.blanked, false);
	CHECK_EQ(m.last_activity_ms, 1000);
}

static void test_reinit_does_not_clear_blanked(void)
{
	struct screen_power_model m = { 0 };

	CHECK_EQ(screen_power_model_init(&m, 1000), true);
	CHECK_EQ(screen_power_model_take_blank(&m, 1000 + TIMEOUT_MS), true);
	CHECK_EQ(m.blanked, true);

	CHECK_EQ(screen_power_model_init(&m, 9000), false);
	CHECK_EQ(m.initialized, true);
	CHECK_EQ(m.blanked, true);
	CHECK_EQ(m.last_activity_ms, 1000);
}

static void test_note_activity_before_init(void)
{
	struct screen_power_model m = { 0 };
	bool wake = true;

	CHECK_EQ(screen_power_model_note_activity(&m, 4321, &wake), false);
	CHECK_EQ(wake, false);
	CHECK_EQ(m.initialized, false);
	CHECK_EQ(m.blanked, false);
	CHECK_EQ(m.last_activity_ms, 0);
}

static void test_note_activity_after_init(void)
{
	struct screen_power_model m = { 0 };
	bool wake = true;

	CHECK_EQ(screen_power_model_init(&m, 1000), true);

	CHECK_EQ(screen_power_model_note_activity(&m, 2500, &wake), true);
	CHECK_EQ(wake, false);
	CHECK_EQ(m.initialized, true);
	CHECK_EQ(m.blanked, false);
	CHECK_EQ(m.last_activity_ms, 2500);
}

static void test_blank_at_exact_timeout(void)
{
	struct screen_power_model m = { 0 };

	CHECK_EQ(screen_power_model_init(&m, 10000), true);

	/* One millisecond before the timeout: still awake. */
	CHECK_EQ(screen_power_model_take_blank(&m, 10000 + TIMEOUT_MS - 1), false);
	CHECK_EQ(m.blanked, false);

	/* Exactly at the timeout: blanks. */
	CHECK_EQ(screen_power_model_take_blank(&m, 10000 + TIMEOUT_MS), true);
	CHECK_EQ(m.blanked, true);

	/* Already blanked: no further blank request. */
	CHECK_EQ(screen_power_model_take_blank(&m, 10000 + TIMEOUT_MS + 1), false);
	CHECK_EQ(m.blanked, true);
}

static void test_blank_before_init(void)
{
	struct screen_power_model m = { 0 };

	CHECK_EQ(screen_power_model_take_blank(&m, 1LL << 40), false);
	CHECK_EQ(m.initialized, false);
	CHECK_EQ(m.blanked, false);
	CHECK_EQ(m.last_activity_ms, 0);
}

static void test_activity_restarts_timeout(void)
{
	struct screen_power_model m = { 0 };
	bool wake = true;

	CHECK_EQ(screen_power_model_init(&m, 1000), true);
	CHECK_EQ(screen_power_model_note_activity(&m, 5000, &wake), true);
	CHECK_EQ(wake, false);

	CHECK_EQ(screen_power_model_take_blank(&m, 5000 + TIMEOUT_MS - 1), false);
	CHECK_EQ(screen_power_model_take_blank(&m, 5000 + TIMEOUT_MS), true);
	CHECK_EQ(m.blanked, true);
}

static void test_activity_while_blanked_and_wake(void)
{
	struct screen_power_model m = { 0 };
	bool wake = false;

	CHECK_EQ(screen_power_model_init(&m, 0), true);
	CHECK_EQ(screen_power_model_take_blank(&m, TIMEOUT_MS), true);
	CHECK_EQ(m.blanked, true);

	/* Activity while blanked reports wake but stays blanked until take_wake. */
	CHECK_EQ(screen_power_model_note_activity(&m, TIMEOUT_MS + 100, &wake), true);
	CHECK_EQ(wake, true);
	CHECK_EQ(m.blanked, true);
	CHECK_EQ(m.last_activity_ms, TIMEOUT_MS + 100);

	/* Repeated activity while still blanked keeps reporting wake. */
	wake = false;
	CHECK_EQ(screen_power_model_note_activity(&m, TIMEOUT_MS + 200, &wake), true);
	CHECK_EQ(wake, true);
	CHECK_EQ(m.blanked, true);
	CHECK_EQ(m.last_activity_ms, TIMEOUT_MS + 200);

	CHECK_EQ(screen_power_model_take_wake(&m), true);
	CHECK_EQ(m.blanked, false);

	CHECK_EQ(screen_power_model_take_wake(&m), false);
	CHECK_EQ(m.blanked, false);
}

static void test_wake_without_blank(void)
{
	struct screen_power_model m = { 0 };

	CHECK_EQ(screen_power_model_take_wake(&m), false);
	CHECK_EQ(m.initialized, false);

	CHECK_EQ(screen_power_model_init(&m, 1000), true);
	CHECK_EQ(screen_power_model_take_wake(&m), false);
	CHECK_EQ(m.blanked, false);
}

static void test_wake_requires_initialized(void)
{
	struct screen_power_model m = { 0 };

	/* Stale blanked flag without initialization is not woken. */
	m.blanked = true;
	CHECK_EQ(screen_power_model_take_wake(&m), false);
	CHECK_EQ(m.blanked, true);
	CHECK_EQ(m.initialized, false);
}

static void test_large_timestamps(void)
{
	struct screen_power_model m = { 0 };
	const int64_t base = 1LL << 40;

	CHECK_EQ(screen_power_model_init(&m, base), true);
	CHECK_EQ(screen_power_model_take_blank(&m, base + TIMEOUT_MS - 1), false);
	CHECK_EQ(screen_power_model_take_blank(&m, base + TIMEOUT_MS), true);
	CHECK_EQ(m.blanked, true);
	CHECK_EQ(m.last_activity_ms, base);
}

int main(void)
{
	test_timeout_constant();
	test_init_sets_state_once();
	test_reinit_does_not_clear_blanked();
	test_note_activity_before_init();
	test_note_activity_after_init();
	test_blank_at_exact_timeout();
	test_blank_before_init();
	test_activity_restarts_timeout();
	test_activity_while_blanked_and_wake();
	test_wake_without_blank();
	test_wake_requires_initialized();
	test_large_timestamps();

	TEST_RETURN();
}
