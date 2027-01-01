/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/vu_meter_model.h>

#include "test.h"

static void test_reset(void)
{
	struct vu_meter_model m;

	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 50, 400, 9, false);

	CHECK_NEAR(vu_meter_model_heat(&m), 100.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 100.0, 1e-4);
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 22);

	vu_meter_model_reset(&m, 2000);

	CHECK_NEAR(vu_meter_model_heat(&m), 0.0, 0.0);
	CHECK_NEAR(vu_meter_model_peak(&m), 0.0, 0.0);
	CHECK_EQ(vu_meter_model_last_update_ms(&m), 2000);
	CHECK_EQ(vu_meter_model_wpm(&m, 1), 0);
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 0);
	CHECK_EQ(vu_meter_model_wpm(&m, 10), 0);

	/* Old buckets must not leak into the next measurement. */
	vu_meter_model_tick(&m, 2050, 400, 1, false);

	CHECK_EQ(vu_meter_model_wpm(&m, 10), 1);
}

static void test_single_key_wpm(void)
{
	struct vu_meter_model m;

	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 50, 400, 1, false);

	CHECK_NEAR(vu_meter_model_heat(&m), 12.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 12.0, 1e-4);
	CHECK_EQ(vu_meter_model_last_update_ms(&m), 50);
	/* (1 * 12 + 5 / 2) / 5 = 14 / 5 = 2 */
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 2);
	/* (1 * 12 + 1 / 2) / 1 = 12 */
	CHECK_EQ(vu_meter_model_wpm(&m, 1), 12);
	/* (1 * 12 + 10 / 2) / 10 = 17 / 10 = 1 */
	CHECK_EQ(vu_meter_model_wpm(&m, 10), 1);

	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 50, 400, 2, false);

	CHECK_NEAR(vu_meter_model_heat(&m), 24.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 24.0, 1e-4);
	/* (2 * 12 + 5 / 2) / 5 = 26 / 5 = 5 */
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 5);
}

static void test_decay(void)
{
	struct vu_meter_model m;

	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 50, 400, 9, false);

	CHECK_NEAR(vu_meter_model_heat(&m), 100.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 100.0, 1e-4);

	/* Heat halves over 400 ms; peak uses a doubled half-life: 2^-0.5. */
	vu_meter_model_tick(&m, 450, 400, 0, false);

	CHECK_NEAR(vu_meter_model_heat(&m), 50.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 70.710678, 1e-4);
	CHECK(vu_meter_model_peak(&m) >= vu_meter_model_heat(&m));
}

static void test_gap(void)
{
	struct vu_meter_model m;

	/* Exactly 500 ms still decays, no reset. */
	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 50, 400, 9, false);
	vu_meter_model_tick(&m, 550, 400, 0, false);

	CHECK_NEAR(vu_meter_model_heat(&m), 42.044821, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 64.841977, 1e-4);

	/* 501 ms resets heat/peak/buckets, then applies the keys of that tick. */
	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 50, 400, 9, false);
	vu_meter_model_tick(&m, 551, 400, 2, false);

	CHECK_NEAR(vu_meter_model_heat(&m), 24.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 24.0, 1e-4);
	CHECK_EQ(vu_meter_model_last_update_ms(&m), 551);
	CHECK_EQ(vu_meter_model_wpm(&m, 1), 24);
	CHECK_EQ(vu_meter_model_wpm(&m, 10), 2);
}

static void test_bucket_windows(void)
{
	struct vu_meter_model m;

	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 1000, 400, 1, false);
	CHECK_EQ(vu_meter_model_wpm(&m, 1), 12);
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 2);

	vu_meter_model_tick(&m, 1500, 400, 0, false);
	CHECK_EQ(vu_meter_model_wpm(&m, 1), 12);
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 2);

	/* 1000 ms later the 1 s window no longer covers the key. */
	vu_meter_model_tick(&m, 2000, 400, 0, false);
	CHECK_EQ(vu_meter_model_wpm(&m, 1), 0);
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 2);

	/* Current bucket is included immediately. */
	vu_meter_model_tick(&m, 2050, 400, 1, false);
	CHECK_EQ(vu_meter_model_wpm(&m, 1), 12);
	/* Both keys are inside the 5 s window: (2 * 12 + 2) / 5 = 5 */
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 5);
}

static void test_bucket_wrap(void)
{
	struct vu_meter_model m;

	vu_meter_model_reset(&m, 0);
	/* Bucket tick 195 holds one key. */
	vu_meter_model_tick(&m, 9750, 400, 1, false);

	for (int i = 1; i <= 19; i++) {
		vu_meter_model_tick(&m, 9750 + (int64_t)i * 500, 400, 0, false);
	}
	/* Bucket tick 394: the 10 s window still covers bucket 195. */
	vu_meter_model_tick(&m, 19700, 400, 0, false);
	CHECK_EQ(vu_meter_model_wpm(&m, 10), 1);

	/* Bucket tick 395 reuses ring slot 195 and clears the old key. */
	vu_meter_model_tick(&m, 19750, 400, 0, false);
	CHECK_EQ(vu_meter_model_wpm(&m, 10), 0);
	CHECK_EQ(vu_meter_model_wpm(&m, 1), 0);
}

static void test_clamp_and_peak(void)
{
	struct vu_meter_model m;

	/* 9 * 12 = 108 -> clamped to 100. */
	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 50, 400, 9, false);
	CHECK_NEAR(vu_meter_model_heat(&m), 100.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 100.0, 1e-4);

	/* Decay then add 1 key: 91.7004 + 12 = 103.7004 -> clamped to 100. */
	vu_meter_model_tick(&m, 100, 400, 1, false);
	CHECK_NEAR(vu_meter_model_heat(&m), 100.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 100.0, 1e-4);
	CHECK(vu_meter_model_peak(&m) >= vu_meter_model_heat(&m));

	/* clear_peak drops the peak to the (decayed) current heat. */
	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 50, 400, 9, false);
	vu_meter_model_tick(&m, 450, 400, 0, false);
	CHECK_NEAR(vu_meter_model_heat(&m), 50.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 70.710678, 1e-4);

	/* 50 * 2^(-50/400) = 45.850202 */
	vu_meter_model_tick(&m, 500, 400, 0, true);
	CHECK_NEAR(vu_meter_model_heat(&m), 45.850202, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 45.850202, 1e-4);
	CHECK(vu_meter_model_peak(&m) >= vu_meter_model_heat(&m));
}

static void test_heat_snap(void)
{
	struct vu_meter_model m;
	int64_t now = 50;

	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, now, 400, 1, false);

	for (int i = 0; i < 8; i++) {
		now += 500;
		vu_meter_model_tick(&m, now, 400, 0, false);
	}

	/* 4000 ms after the key: 12 * 2^-10 = 0.01171875, above the snap. */
	CHECK_EQ(now, 4050);
	CHECK_NEAR(vu_meter_model_heat(&m), 0.01171875, 1e-4);

	now += 500;
	vu_meter_model_tick(&m, now, 400, 0, false);

	/* 4500 ms after the key: 12 * 2^-11.25 = 0.00493, snapped to zero. */
	CHECK_NEAR(vu_meter_model_heat(&m), 0.0, 0.0);
}

static void test_dt_non_positive(void)
{
	struct vu_meter_model m;

	vu_meter_model_reset(&m, 1000);
	vu_meter_model_tick(&m, 1050, 400, 1, false);

	CHECK_NEAR(vu_meter_model_heat(&m), 12.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 12.0, 1e-4);
	CHECK_EQ(vu_meter_model_last_update_ms(&m), 1050);
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 2);

	/* Zero delta: keys and clear_peak must not be consumed. */
	vu_meter_model_tick(&m, 1050, 400, 5, true);
	CHECK_NEAR(vu_meter_model_heat(&m), 12.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 12.0, 1e-4);
	CHECK_EQ(vu_meter_model_last_update_ms(&m), 1050);
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 2);

	/* Negative delta: same, no changes at all. */
	vu_meter_model_tick(&m, 900, 400, 5, true);
	CHECK_NEAR(vu_meter_model_heat(&m), 12.0, 1e-4);
	CHECK_NEAR(vu_meter_model_peak(&m), 12.0, 1e-4);
	CHECK_EQ(vu_meter_model_last_update_ms(&m), 1050);
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 2);
}

static void test_bucket_saturation(void)
{
	struct vu_meter_model m;

	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 50, 400, 40000, false);
	/* Same 50 ms bucket: 40000 + 30000 = 70000 -> saturates at 65535. */
	vu_meter_model_tick(&m, 90, 400, 30000, false);

	CHECK_EQ(vu_meter_model_wpm(&m, 1), 65535 * 12);
	/* (65535 * 12 + 5 / 2) / 5 = 786422 / 5 = 157284 */
	CHECK_EQ(vu_meter_model_wpm(&m, 5), 157284);
}

static void test_wpm_window_clamp(void)
{
	struct vu_meter_model m;

	vu_meter_model_reset(&m, 0);
	vu_meter_model_tick(&m, 50, 400, 1, false);

	/*
	 * window_s = 15 requests 300 slots but only 200 exist: sum = 1,
	 * (1 * 12 + 15 / 2) / 15 = 19 / 15 = 1. An unclamped loop would
	 * count the key twice and yield 2.
	 */
	CHECK_EQ(vu_meter_model_wpm(&m, 15), 1);
}

int main(void)
{
	test_reset();
	test_single_key_wpm();
	test_decay();
	test_gap();
	test_bucket_windows();
	test_bucket_wrap();
	test_clamp_and_peak();
	test_heat_snap();
	test_dt_non_positive();
	test_bucket_saturation();
	test_wpm_window_clamp();

	TEST_RETURN();
}
