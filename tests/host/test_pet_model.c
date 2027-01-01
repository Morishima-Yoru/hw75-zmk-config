/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/pet_model.h>

#include "test.h"

static void test_reset_defaults(void)
{
	struct pet_model m;

	pet_model_reset(&m, 1000);

	CHECK_NEAR(pet_model_heat(&m), 0.0, 0.0);
	CHECK_EQ(pet_model_last_update_ms(&m), 1000);
	CHECK_EQ(m.last_activity_ms, 1000);
	CHECK_EQ(m.heart_until_ms, 0);
	CHECK_EQ(m.blink_until_ms, 0);
	CHECK_EQ(m.next_blink_ms, 4500);

	/* Reset clears all timing state accumulated by earlier ticks. */
	pet_model_tick(&m, 1050, 400, 9, true);
	CHECK_NEAR(pet_model_heat(&m), 100.0, 1e-4);
	CHECK_EQ(m.heart_until_ms, 1050 + 1000);

	pet_model_reset(&m, 5000);
	CHECK_NEAR(pet_model_heat(&m), 0.0, 0.0);
	CHECK_EQ(pet_model_last_update_ms(&m), 5000);
	CHECK_EQ(m.last_activity_ms, 5000);
	CHECK_EQ(m.heart_until_ms, 0);
	CHECK_EQ(m.blink_until_ms, 0);
	CHECK_EQ(m.next_blink_ms, 8500);
}

static void test_non_positive_dt_ignored(void)
{
	struct pet_model m;

	pet_model_reset(&m, 1000);
	CHECK_EQ(pet_model_tick(&m, 1050, 400, 1, false), PET_FRAME_IDLE);
	CHECK_NEAR(pet_model_heat(&m), 12.0, 1e-4);
	CHECK_EQ(pet_model_last_update_ms(&m), 1050);
	CHECK_EQ(m.last_activity_ms, 1050);

	/* Zero delta: keys and pet request are not consumed, nothing changes. */
	CHECK_EQ(pet_model_tick(&m, 1050, 400, 5, true), -1);
	CHECK_NEAR(pet_model_heat(&m), 12.0, 1e-4);
	CHECK_EQ(pet_model_last_update_ms(&m), 1050);
	CHECK_EQ(m.last_activity_ms, 1050);
	CHECK_EQ(m.heart_until_ms, 0);

	/* Negative delta: same, no changes at all. */
	CHECK_EQ(pet_model_tick(&m, 900, 400, 5, true), -1);
	CHECK_NEAR(pet_model_heat(&m), 12.0, 1e-4);
	CHECK_EQ(pet_model_last_update_ms(&m), 1050);
	CHECK_EQ(m.last_activity_ms, 1050);
	CHECK_EQ(m.heart_until_ms, 0);
}

static void test_decay_half_life(void)
{
	struct pet_model m;

	pet_model_reset(&m, 0);
	pet_model_tick(&m, 50, 400, 9, false);
	CHECK_NEAR(pet_model_heat(&m), 100.0, 1e-4);
	CHECK_EQ(pet_model_last_update_ms(&m), 50);
	CHECK_EQ(m.last_activity_ms, 50);

	/* One 400 ms half-life later: 100 * 2^-1 = 50. Still excited. */
	CHECK_EQ(pet_model_tick(&m, 450, 400, 0, false), PET_FRAME_EXCITED_0);
	CHECK_NEAR(pet_model_heat(&m), 50.0, 1e-4);

	/* Another half-life: 25 < 40, awake and idle. */
	CHECK_EQ(pet_model_tick(&m, 850, 400, 0, false), PET_FRAME_IDLE);
	CHECK_NEAR(pet_model_heat(&m), 25.0, 1e-4);
}

static void test_half_life_clamped(void)
{
	struct pet_model m;

	pet_model_reset(&m, 0);
	CHECK_EQ(pet_model_tick(&m, 50, 0, 9, false), PET_FRAME_EXCITED_0);
	CHECK_NEAR(pet_model_heat(&m), 100.0, 1e-4);

	/* half_life_ms = 0 clamps to 1 ms, so 1 ms halves the heat. */
	CHECK_EQ(pet_model_tick(&m, 51, 0, 0, false), PET_FRAME_EXCITED_0);
	CHECK_NEAR(pet_model_heat(&m), 50.0, 1e-4);
}

static void test_reset_gap(void)
{
	struct pet_model m;

	/* dt == 500 still decays: 100 * 2^(-500/400) = 42.044821. */
	pet_model_reset(&m, 0);
	pet_model_tick(&m, 50, 400, 9, false);
	/* 550 / 180 = 3 -> odd. */
	CHECK_EQ(pet_model_tick(&m, 550, 400, 0, false), PET_FRAME_EXCITED_1);
	CHECK_NEAR(pet_model_heat(&m), 42.044821, 1e-4);

	/* dt == 501 resets heat before this tick's keys are applied: 2 * 12. */
	pet_model_reset(&m, 0);
	pet_model_tick(&m, 50, 400, 9, false);
	CHECK_EQ(pet_model_tick(&m, 551, 400, 2, false), PET_FRAME_IDLE);
	CHECK_NEAR(pet_model_heat(&m), 24.0, 1e-4);
	CHECK_EQ(pet_model_last_update_ms(&m), 551);
	CHECK_EQ(m.last_activity_ms, 551);
}

static void test_keys_and_activity(void)
{
	struct pet_model m;

	pet_model_reset(&m, 0);
	CHECK_EQ(pet_model_tick(&m, 50, 400, 1, false), PET_FRAME_IDLE);
	CHECK_NEAR(pet_model_heat(&m), 12.0, 1e-4);
	CHECK_EQ(m.last_activity_ms, 50);

	/* keys == 0 decays but leaves last_activity untouched. */
	pet_model_tick(&m, 100, 400, 0, false);
	/* 12 * 2^(-50/400) = 11.004049 */
	CHECK_NEAR(pet_model_heat(&m), 11.004049, 1e-4);
	CHECK_EQ(m.last_activity_ms, 50);

	/* 2 more keys: 12 * 2^(-100/400) + 24 = 10.090757 + 24. */
	pet_model_tick(&m, 150, 400, 2, false);
	CHECK_NEAR(pet_model_heat(&m), 34.090757, 1e-4);
	CHECK_EQ(m.last_activity_ms, 150);

	/* 9 keys: 108 -> capped at 100. */
	pet_model_reset(&m, 0);
	pet_model_tick(&m, 50, 400, 9, false);
	CHECK_NEAR(pet_model_heat(&m), 100.0, 1e-4);
	CHECK_EQ(m.last_activity_ms, 50);

	/* 8 keys then 1 key after decay: 96 * 2^(-50/400) + 12 = 100.032388. */
	pet_model_reset(&m, 0);
	pet_model_tick(&m, 50, 400, 8, false);
	CHECK_NEAR(pet_model_heat(&m), 96.0, 1e-4);
	pet_model_tick(&m, 100, 400, 1, false);
	CHECK_NEAR(pet_model_heat(&m), 100.0, 1e-4);
}

static void test_pet_request_heart(void)
{
	struct pet_model m;

	pet_model_reset(&m, 0);
	/* Heart runs for 1000 ms; frame alternates on 200 ms parity. */
	CHECK_EQ(pet_model_tick(&m, 100, 400, 0, true), PET_FRAME_LOVE_0);
	CHECK_EQ(m.heart_until_ms, 1100);
	CHECK_EQ(m.last_activity_ms, 100);
	CHECK_EQ(pet_model_tick(&m, 300, 400, 0, false), PET_FRAME_LOVE_1);
	CHECK_EQ(pet_model_tick(&m, 500, 400, 0, false), PET_FRAME_LOVE_0);
	CHECK_EQ(pet_model_tick(&m, 700, 400, 0, false), PET_FRAME_LOVE_1);
	CHECK_EQ(pet_model_tick(&m, 900, 400, 0, false), PET_FRAME_LOVE_0);

	/* At heart_until the heart expires; activity is still recent. */
	CHECK_EQ(pet_model_tick(&m, 1100, 400, 0, false), PET_FRAME_IDLE);
}

static void test_precedence_heart_over_excited(void)
{
	struct pet_model m;

	pet_model_reset(&m, 0);
	/* 9 keys hit heat max; pet request keeps the LOVE frame on top. */
	CHECK_EQ(pet_model_tick(&m, 100, 1000, 9, true), PET_FRAME_LOVE_0);
	CHECK_NEAR(pet_model_heat(&m), 100.0, 1e-4);

	/* 600 lies inside the heart window; 600 / 200 = 3 -> odd. */
	CHECK_EQ(pet_model_tick(&m, 600, 1000, 0, false), PET_FRAME_LOVE_1);
	CHECK_NEAR(pet_model_heat(&m), 70.710678, 1e-4);

	/* Heart expires at 1100; heat is 50 >= 40 -> excited, 1100 / 180 = 6. */
	CHECK_EQ(pet_model_tick(&m, 1100, 1000, 0, false), PET_FRAME_EXCITED_0);
	CHECK_NEAR(pet_model_heat(&m), 50.0, 1e-4);

	/* A pet request during sleep conditions still shows the heart. */
	pet_model_reset(&m, 0);
	CHECK_EQ(pet_model_tick(&m, 10000, 400, 0, true), PET_FRAME_LOVE_0);
	CHECK_EQ(m.heart_until_ms, 11000);
	CHECK_EQ(m.last_activity_ms, 10000);
}

static void test_excited_threshold_and_parity(void)
{
	struct pet_model m;

	/* 3 keys = 36 < 40: awake, not excited. */
	pet_model_reset(&m, 0);
	CHECK_EQ(pet_model_tick(&m, 50, 400, 3, false), PET_FRAME_IDLE);
	CHECK_NEAR(pet_model_heat(&m), 36.0, 1e-4);

	/* 4 keys = 48 >= 40: excited, parity on now / 180. */
	pet_model_reset(&m, 0);
	CHECK_EQ(pet_model_tick(&m, 50, 400, 4, false), PET_FRAME_EXCITED_0);
	CHECK_NEAR(pet_model_heat(&m), 48.0, 1e-4);

	/* now 230: 230 / 180 = 1 -> odd. Heat: 48 * 2^(-180/4000). */
	CHECK_EQ(pet_model_tick(&m, 230, 4000, 0, false), PET_FRAME_EXCITED_1);
	CHECK_NEAR(pet_model_heat(&m), 46.52591, 1e-3);
	/* now 410: 410 / 180 = 2 -> even. */
	CHECK_EQ(pet_model_tick(&m, 410, 4000, 0, false), PET_FRAME_EXCITED_0);
	/* now 590: 590 / 180 = 3 -> odd. */
	CHECK_EQ(pet_model_tick(&m, 590, 4000, 0, false), PET_FRAME_EXCITED_1);

	/* One half-life after 48: 24 < 40, no longer excited. */
	pet_model_reset(&m, 0);
	pet_model_tick(&m, 50, 400, 4, false);
	CHECK_EQ(pet_model_tick(&m, 450, 400, 0, false), PET_FRAME_IDLE);
	CHECK_NEAR(pet_model_heat(&m), 24.0, 1e-4);
}

static void test_sleep(void)
{
	struct pet_model m;

	/* Exactly 10000 ms without activity enters the sleep frame. */
	pet_model_reset(&m, 0);
	CHECK_EQ(pet_model_tick(&m, 10000, 400, 0, false), PET_FRAME_SLEEP_0);

	/* 10600 / 600 = 17 -> odd. */
	pet_model_reset(&m, 0);
	CHECK_EQ(pet_model_tick(&m, 10600, 400, 0, false), PET_FRAME_SLEEP_1);

	/* 9999 ms is still awake; the blink arm due at 3500 wins over idle. */
	pet_model_reset(&m, 0);
	CHECK_EQ(pet_model_tick(&m, 9999, 400, 0, false), PET_FRAME_BLINK);
	CHECK_EQ(m.blink_until_ms, 9999 + 250);
	CHECK_EQ(m.next_blink_ms, 9999 + 3500 + ((9999 / 1000) % 3) * 500);
}

static void test_activity_resets_sleep(void)
{
	struct pet_model m;

	pet_model_reset(&m, 0);
	/* Key at 9000 keeps the pet awake and arms a blink at 9000. */
	CHECK_EQ(pet_model_tick(&m, 9000, 400, 1, false), PET_FRAME_BLINK);
	CHECK_EQ(m.last_activity_ms, 9000);
	CHECK_EQ(m.blink_until_ms, 9250);
	CHECK_EQ(m.next_blink_ms, 12500);

	CHECK_EQ(pet_model_tick(&m, 9100, 400, 0, false), PET_FRAME_BLINK);
	CHECK_EQ(pet_model_tick(&m, 9250, 400, 0, false), PET_FRAME_IDLE);

	/* Blink due at 12500; 13000 - 9000 = 4000 < 10000 stays awake. */
	CHECK_EQ(pet_model_tick(&m, 13000, 400, 0, false), PET_FRAME_BLINK);
	CHECK_EQ(m.blink_until_ms, 13250);
	CHECK_EQ(m.next_blink_ms, 13000 + 3500 + ((13000 / 1000) % 3) * 500);
	CHECK_EQ(pet_model_tick(&m, 14000, 400, 0, false), PET_FRAME_IDLE);

	/* 18999 - 9000 = 9999: still awake, blink due at 17000 starts. */
	CHECK_EQ(pet_model_tick(&m, 18999, 400, 0, false), PET_FRAME_BLINK);
	CHECK_EQ(m.next_blink_ms, 18999 + 3500 + ((18999 / 1000) % 3) * 500);

	/* 19000 - 9000 = 10000: sleep wins; 19000 / 600 = 31 -> odd. */
	CHECK_EQ(pet_model_tick(&m, 19000, 400, 0, false), PET_FRAME_SLEEP_1);
}

static void test_blink_schedule(void)
{
	struct pet_model m;

	pet_model_reset(&m, 0);
	CHECK_EQ(m.next_blink_ms, 3500);

	CHECK_EQ(pet_model_tick(&m, 3400, 400, 0, false), PET_FRAME_IDLE);
	CHECK_EQ(m.blink_until_ms, 0);

	/* Blink starts at 3500, lasts 250 ms, next at 3500 + 3500 + 0. */
	CHECK_EQ(pet_model_tick(&m, 3500, 400, 0, false), PET_FRAME_BLINK);
	CHECK_EQ(m.blink_until_ms, 3750);
	CHECK_EQ(m.next_blink_ms, 7000);

	CHECK_EQ(pet_model_tick(&m, 3749, 400, 0, false), PET_FRAME_BLINK);
	CHECK_EQ(pet_model_tick(&m, 3750, 400, 0, false), PET_FRAME_IDLE);
	CHECK_EQ(m.next_blink_ms, 7000);

	CHECK_EQ(pet_model_tick(&m, 6999, 400, 0, false), PET_FRAME_IDLE);

	/* Second blink at 7000: (7000 / 1000) % 3 = 1 -> next at 11000. */
	CHECK_EQ(pet_model_tick(&m, 7000, 400, 0, false), PET_FRAME_BLINK);
	CHECK_EQ(m.blink_until_ms, 7250);
	CHECK_EQ(m.next_blink_ms, 11000);
	CHECK_EQ(pet_model_tick(&m, 7249, 400, 0, false), PET_FRAME_BLINK);
	CHECK_EQ(pet_model_tick(&m, 7250, 400, 0, false), PET_FRAME_IDLE);

	/* One key at 8000 keeps the pet awake past the 10 s sleep boundary. */
	CHECK_EQ(pet_model_tick(&m, 8000, 400, 1, false), PET_FRAME_IDLE);
	CHECK_EQ(m.last_activity_ms, 8000);

	/* Third blink at 11000: (11000 / 1000) % 3 = 2 -> next at 15500. */
	CHECK_EQ(pet_model_tick(&m, 11000, 400, 0, false), PET_FRAME_BLINK);
	CHECK_EQ(m.blink_until_ms, 11250);
	CHECK_EQ(m.next_blink_ms, 15500);
	CHECK_EQ(pet_model_tick(&m, 11250, 400, 0, false), PET_FRAME_IDLE);

	/* Fourth blink at 15500: (15500 / 1000) % 3 = 0 -> next at 19000. */
	CHECK_EQ(pet_model_tick(&m, 15500, 400, 0, false), PET_FRAME_BLINK);
	CHECK_EQ(m.blink_until_ms, 15750);
	CHECK_EQ(m.next_blink_ms, 19000);
}

static void test_excited_over_sleep(void)
{
	struct pet_model m;

	/* Heat stays above 40 while no activity happens for 10000 ms. */
	pet_model_reset(&m, 0);
	CHECK_EQ(pet_model_tick(&m, 100, 20000, 9, false), PET_FRAME_EXCITED_0);
	CHECK_NEAR(pet_model_heat(&m), 100.0, 1e-4);

	for (int i = 1; i <= 19; i++) {
		int frame = pet_model_tick(&m, 100 + (int64_t)i * 500, 20000, 0, false);

		CHECK(frame == PET_FRAME_EXCITED_0 || frame == PET_FRAME_EXCITED_1);
	}

	/*
	 * now = 10100: 10100 - 100 = 10000 ms since activity (sleep would
	 * apply), but heat = 100 * 2^(-10000/20000) = 70.710678 >= 40 and
	 * 10100 / 180 = 56 even -> excited wins over sleep.
	 */
	CHECK_EQ(pet_model_tick(&m, 10100, 20000, 0, false), PET_FRAME_EXCITED_0);
	CHECK_EQ(pet_model_last_update_ms(&m), 10100);
	CHECK_NEAR(pet_model_heat(&m), 70.710678, 1e-2);
}

static void test_frame_ids(void)
{
	CHECK_EQ(PET_FRAME_IDLE, 0);
	CHECK_EQ(PET_FRAME_BLINK, 1);
	CHECK_EQ(PET_FRAME_EXCITED_0, 2);
	CHECK_EQ(PET_FRAME_EXCITED_1, 3);
	CHECK_EQ(PET_FRAME_SLEEP_0, 4);
	CHECK_EQ(PET_FRAME_SLEEP_1, 5);
	CHECK_EQ(PET_FRAME_LOVE_0, 6);
	CHECK_EQ(PET_FRAME_LOVE_1, 7);
}

int main(void)
{
	test_reset_defaults();
	test_non_positive_dt_ignored();
	test_decay_half_life();
	test_half_life_clamped();
	test_reset_gap();
	test_keys_and_activity();
	test_pet_request_heart();
	test_precedence_heart_over_excited();
	test_excited_threshold_and_parity();
	test_sleep();
	test_activity_resets_sleep();
	test_blink_schedule();
	test_excited_over_sleep();
	test_frame_ids();

	TEST_RETURN();
}
