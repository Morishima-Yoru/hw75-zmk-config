/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/typing_heat.h>

#include <math.h>

#include "test.h"

static void test_constants(void)
{
	CHECK_NEAR(TYPING_HEAT_PER_KEY, 12.0, 0.0);
	CHECK_NEAR(TYPING_HEAT_MAX, 100.0, 0.0);
	CHECK_EQ(TYPING_HEAT_RESET_GAP_MS, 500);
}

static void test_reset(void)
{
	struct typing_heat h;

	typing_heat_reset(&h, 1234);
	CHECK_NEAR(typing_heat_value(&h), 0.0, 0.0);
	CHECK_EQ(typing_heat_last_update_ms(&h), 1234);

	/* A later reset clears any accumulated heat and moves the timestamp. */
	CHECK_EQ(typing_heat_update(&h, 1284, 400, 9), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 100.0, 1e-4);
	typing_heat_reset(&h, 5000);
	CHECK_NEAR(typing_heat_value(&h), 0.0, 0.0);
	CHECK_EQ(typing_heat_last_update_ms(&h), 5000);
}

static void test_increment_and_cap(void)
{
	struct typing_heat h;

	typing_heat_reset(&h, 0);
	CHECK_EQ(typing_heat_update(&h, 50, 400, 1), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 12.0, 1e-4);
	CHECK_EQ(typing_heat_last_update_ms(&h), 50);

	/* 8 keys = 96, then 96 * 2^(-50/400) + 12 = 100.032 -> capped at 100. */
	typing_heat_reset(&h, 0);
	CHECK_EQ(typing_heat_update(&h, 50, 400, 8), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 96.0, 1e-4);
	CHECK_EQ(typing_heat_update(&h, 100, 400, 1), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 100.0, 1e-4);

	/* Multi-key saturation: any large key count clamps at the maximum. */
	typing_heat_reset(&h, 0);
	CHECK_EQ(typing_heat_update(&h, 50, 400, UINT32_MAX), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 100.0, 1e-4);
}

static void test_decay_and_zero_keys(void)
{
	struct typing_heat h;

	typing_heat_reset(&h, 0);
	typing_heat_update(&h, 50, 400, 9);
	CHECK_NEAR(typing_heat_value(&h), 100.0, 1e-4);

	/* Zero keys still decay the heat over the elapsed interval. */
	CHECK_EQ(typing_heat_update(&h, 450, 400, 0), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 50.0, 1e-4);
	CHECK_EQ(typing_heat_last_update_ms(&h), 450);
}

static void test_reset_gap_boundary(void)
{
	struct typing_heat h;

	/* Exactly 500 ms still decays, no reset. */
	typing_heat_reset(&h, 0);
	typing_heat_update(&h, 50, 400, 9);
	CHECK_EQ(typing_heat_update(&h, 550, 400, 0), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 42.044821, 1e-4);

	/* 501 ms resets heat first, then applies the current tick's keys. */
	typing_heat_reset(&h, 0);
	typing_heat_update(&h, 50, 400, 9);
	CHECK_EQ(typing_heat_update(&h, 551, 400, 2), TYPING_HEAT_RESET);
	CHECK_NEAR(typing_heat_value(&h), 24.0, 1e-4);
	CHECK_EQ(typing_heat_last_update_ms(&h), 551);

	/* A gap with zero keys leaves heat at zero. */
	typing_heat_reset(&h, 0);
	typing_heat_update(&h, 50, 400, 9);
	CHECK_EQ(typing_heat_update(&h, 551, 400, 0), TYPING_HEAT_RESET);
	CHECK_NEAR(typing_heat_value(&h), 0.0, 0.0);
}

static void test_half_life_clamp(void)
{
	struct typing_heat h;

	CHECK_EQ(typing_heat_effective_half_life(0), 1);
	CHECK_EQ(typing_heat_effective_half_life(1), 1);
	CHECK_EQ(typing_heat_effective_half_life(400), 400);
	CHECK_NEAR(typing_heat_decay_factor(50, 400), exp2f(-50.0f / 400.0f), 1e-6);

	/* half_life_ms = 0 clamps to 1 ms, so 1 ms halves the heat. */
	typing_heat_reset(&h, 0);
	CHECK_EQ(typing_heat_update(&h, 50, 0, 9), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 100.0, 1e-4);
	CHECK_EQ(typing_heat_update(&h, 51, 0, 0), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 50.0, 1e-4);

	/* Two clamped milliseconds quarter the heat. */
	CHECK_EQ(typing_heat_update(&h, 53, 0, 0), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 12.5, 1e-4);
}

static void test_snap_below(void)
{
	struct typing_heat h;

	typing_heat_reset(&h, 0);
	h.value = 0.005f;
	typing_heat_snap_below(&h, 0.01f);
	CHECK_NEAR(typing_heat_value(&h), 0.0, 0.0);

	h.value = 0.01f;
	typing_heat_snap_below(&h, 0.01f);
	CHECK_NEAR(typing_heat_value(&h), 0.01, 1e-6);

	h.value = 0.02f;
	typing_heat_snap_below(&h, 0.01f);
	CHECK_NEAR(typing_heat_value(&h), 0.02, 1e-6);
}

static void test_monotonic_timestamps(void)
{
	struct typing_heat h;

	typing_heat_reset(&h, 1000);
	CHECK_EQ(typing_heat_update(&h, 1050, 400, 1), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 12.0, 1e-4);
	CHECK_EQ(typing_heat_last_update_ms(&h), 1050);

	/* Same timestamp: no update, keys not consumed. */
	CHECK_EQ(typing_heat_update(&h, 1050, 400, 5), TYPING_HEAT_NO_CHANGE);
	CHECK_NEAR(typing_heat_value(&h), 12.0, 1e-4);
	CHECK_EQ(typing_heat_last_update_ms(&h), 1050);

	/* Backwards timestamp: no update either. */
	CHECK_EQ(typing_heat_update(&h, 900, 400, 5), TYPING_HEAT_NO_CHANGE);
	CHECK_NEAR(typing_heat_value(&h), 12.0, 1e-4);
	CHECK_EQ(typing_heat_last_update_ms(&h), 1050);

	/* Next forward tick decays normally. */
	CHECK_EQ(typing_heat_update(&h, 1100, 400, 0), TYPING_HEAT_UPDATED);
	CHECK_NEAR(typing_heat_value(&h), 11.004049, 1e-4);
	CHECK_EQ(typing_heat_last_update_ms(&h), 1100);
}

int main(void)
{
	test_constants();
	test_reset();
	test_increment_and_cap();
	test_decay_and_zero_keys();
	test_reset_gap_boundary();
	test_half_life_clamp();
	test_snap_below();
	test_monotonic_timestamps();

	TEST_RETURN();
}
