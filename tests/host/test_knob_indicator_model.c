/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/knob_indicator_model.h>

#include "test.h"

static const struct knob_indicator_geometry geometry = {
	.margin = 10,
	.indicator_h = 4,
	.track_h = 108,
};

static void test_init_state(void)
{
	struct knob_indicator_model m;

	knob_indicator_model_init(&m, 1.25f);

	CHECK(!m.visible);
	CHECK_NEAR(m.position_zero, 1.25f, 0.0);
	CHECK_EQ(m.last_item_y, 0);
	CHECK_EQ(m.last_item_h, 0);
}

static void test_visibility_threshold(void)
{
	struct knob_indicator_model m;
	struct knob_indicator_frame frame;

	knob_indicator_model_init(&m, 0.0f);

	/* Just below 0.2f stays hidden and reports no change. */
	CHECK(!knob_indicator_model_step(&m, 0.19999999f, 0.0f, false, &geometry, &frame));
	CHECK(!m.visible);
	CHECK(!frame.visible);
	CHECK(!frame.visibility_changed);
	CHECK(!frame.frame_changed);
	CHECK_EQ(frame.y, 0);
	CHECK_EQ(frame.height, 0);

	/* Exactly 0.2f becomes visible and emits the first frame. */
	CHECK(knob_indicator_model_step(&m, 0.2f, 0.0f, false, &geometry, &frame));
	CHECK(m.visible);
	CHECK(frame.visible);
	CHECK(frame.visibility_changed);
	CHECK(frame.frame_changed);
	CHECK_EQ(frame.y, 68);
	CHECK_EQ(frame.height, 4);

	/* Just above 0.2f also becomes visible. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, 0.2000001f, 0.0f, false, &geometry, &frame));
	CHECK(m.visible);
	CHECK(frame.visible);
	CHECK(frame.visibility_changed);
	CHECK_EQ(frame.y, 68);
	CHECK_EQ(frame.height, 4);

	/* Negative movement uses the same absolute threshold. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(!knob_indicator_model_step(&m, -0.19999999f, 0.0f, false, &geometry,
					 &frame));
	CHECK(!m.visible);

	CHECK(knob_indicator_model_step(&m, -0.2f, 0.0f, false, &geometry, &frame));
	CHECK(m.visible);
	CHECK(frame.visibility_changed);
	CHECK_EQ(frame.y, 55);
	CHECK_EQ(frame.height, 4);
}

static void test_relative_movement(void)
{
	struct knob_indicator_model m;
	struct knob_indicator_frame frame;

	knob_indicator_model_init(&m, 1.0f);
	CHECK(knob_indicator_model_step(&m, 1.5f, 0.0f, false, &geometry, &frame));
	CHECK(frame.visible);
	CHECK_EQ(frame.y, 79);
	CHECK_EQ(frame.height, 4);
	CHECK_NEAR(m.position_zero, 1.0f, 0.0);

	knob_indicator_model_init(&m, 1.0f);
	CHECK(knob_indicator_model_step(&m, 0.5f, 0.0f, false, &geometry, &frame));
	CHECK(frame.visible);
	CHECK_EQ(frame.y, 44);
	CHECK_EQ(frame.height, 4);
	CHECK_NEAR(m.position_zero, 1.0f, 0.0);
}

static void test_absolute_mode(void)
{
	struct knob_indicator_model m;
	struct knob_indicator_frame frame;

	/* Visibility is checked before switching to the absolute-zero delta. */
	knob_indicator_model_init(&m, KNOB_INDICATOR_MODEL_PI);
	CHECK(!knob_indicator_model_step(&m, KNOB_INDICATOR_MODEL_PI, 0.0f, true,
					 &geometry, &frame));
	CHECK(!m.visible);

	/* At PI the absolute delta is zero: centered indicator. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, KNOB_INDICATOR_MODEL_PI, 0.0f, true,
					&geometry, &frame));
	CHECK(frame.visible);
	CHECK(frame.visibility_changed);
	CHECK_EQ(frame.y, 62);
	CHECK_EQ(frame.height, 4);
	CHECK_NEAR(m.position_zero, 0.0f, 0.0);

	/* Slightly past PI uses current_angle - PI, not the relative delta. */
	CHECK(knob_indicator_model_step(&m, KNOB_INDICATOR_MODEL_PI + 0.2f, 0.0f, true,
					&geometry, &frame));
	CHECK(frame.visible);
	CHECK(!frame.visibility_changed);
	CHECK(frame.frame_changed);
	CHECK_EQ(frame.y, 68);
	CHECK_EQ(frame.height, 4);
}

static void test_clamping(void)
{
	struct knob_indicator_model m;
	struct knob_indicator_frame frame;

	/* Just inside the positive limit does not adjust position_zero. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, KNOB_INDICATOR_MODEL_PI_2 - 0.05f, 0.0f, false,
					&geometry, &frame));
	CHECK_EQ(frame.y, 114);
	CHECK_EQ(frame.height, 4);
	CHECK_NEAR(m.position_zero, 0.0f, 0.0);

	/* At the positive limit is not outside: no re-zeroing. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, KNOB_INDICATOR_MODEL_PI_2, 0.0f, false,
					&geometry, &frame));
	CHECK_EQ(frame.y, 116);
	CHECK_EQ(frame.height, 4);
	CHECK_NEAR(m.position_zero, 0.0f, 0.0);

	/* Outside the positive limit clamps and re-zeros to the excess. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, KNOB_INDICATOR_MODEL_PI_2 + 0.1f, 0.0f, false,
					&geometry, &frame));
	CHECK_EQ(frame.y, 116);
	CHECK_EQ(frame.height, 4);
	CHECK_NEAR(m.position_zero, 0.1f, 1e-5);

	/* Just inside the negative limit does not adjust position_zero. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, -KNOB_INDICATOR_MODEL_PI_2 + 0.05f, 0.0f,
					false, &geometry, &frame));
	CHECK_EQ(frame.y, 9);
	CHECK_EQ(frame.height, 4);
	CHECK_NEAR(m.position_zero, 0.0f, 0.0);

	/* At the negative limit is not outside: no re-zeroing. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, -KNOB_INDICATOR_MODEL_PI_2, 0.0f, false,
					&geometry, &frame));
	CHECK_EQ(frame.y, 8);
	CHECK_EQ(frame.height, 4);
	CHECK_NEAR(m.position_zero, 0.0f, 0.0);

	/* Outside the negative limit clamps and re-zeros to the excess. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, -KNOB_INDICATOR_MODEL_PI_2 - 0.1f, 0.0f,
					false, &geometry, &frame));
	CHECK_EQ(frame.y, 8);
	CHECK_EQ(frame.height, 4);
	CHECK_NEAR(m.position_zero, -0.1f, 1e-5);
}

static void test_tail_height(void)
{
	struct knob_indicator_model m;
	struct knob_indicator_frame frame;

	/* tail_h = 3.9: below the >4 threshold, no change from the base frame. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, 0.5f, 0.39f, false, &geometry, &frame));
	CHECK_EQ(frame.y, 79);
	CHECK_EQ(frame.height, 4);

	/* tail_h = 4.0 exactly: threshold is strictly greater than 4. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, 0.5f, 0.4f, false, &geometry, &frame));
	CHECK_EQ(frame.y, 79);
	CHECK_EQ(frame.height, 4);

	/* tail_h just over 4 extends the height and shifts y upward by tail_h / 2. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, 0.5f, 0.4000001f, false, &geometry, &frame));
	CHECK_EQ(frame.y, 77);
	CHECK_EQ(frame.height, 8);

	/* Negative target voltage uses the absolute tail height. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, 0.5f, -0.5f, false, &geometry, &frame));
	CHECK_EQ(frame.y, 76);
	CHECK_EQ(frame.height, 9);

	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, 0.5f, -0.39f, false, &geometry, &frame));
	CHECK_EQ(frame.y, 79);
	CHECK_EQ(frame.height, 4);
}

static void test_integer_truncation(void)
{
	struct knob_indicator_model m;
	struct knob_indicator_frame frame;

	/* item_y = 60.8754 -> margin + item_y - 2 = 68.8754 -> y 68. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, 0.2f, 0.0f, false, &geometry, &frame));
	CHECK_EQ(frame.y, 68);
	CHECK_EQ(frame.height, 4);

	/* tail_h = 4.5 -> item_h = 8.5 truncates to 8; y shifts by 2.25. */
	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, 0.5f, 0.45f, false, &geometry, &frame));
	CHECK_EQ(frame.y, 76);
	CHECK_EQ(frame.height, 8);
}

static void test_suppression_and_update(void)
{
	struct knob_indicator_model m;
	struct knob_indicator_frame frame;

	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, 0.5f, 0.0f, false, &geometry, &frame));
	CHECK(frame.frame_changed);
	CHECK_EQ(frame.y, 79);
	CHECK_EQ(frame.height, 4);

	/* Same input produces the same pixel frame: suppressed. */
	CHECK(!knob_indicator_model_step(&m, 0.5f, 0.0f, false, &geometry, &frame));
	CHECK(frame.visible);
	CHECK(!frame.visibility_changed);
	CHECK(!frame.frame_changed);
	CHECK_EQ(frame.y, 79);
	CHECK_EQ(frame.height, 4);
	CHECK_EQ(m.last_item_y, 79);
	CHECK_EQ(m.last_item_h, 4);

	/* Small movement still truncating to the same pixel y/h is suppressed. */
	CHECK(!knob_indicator_model_step(&m, 0.501f, 0.0f, false, &geometry, &frame));
	CHECK(!frame.frame_changed);
	CHECK_EQ(frame.y, 79);
	CHECK_EQ(frame.height, 4);

	/* Larger movement emits a new frame. */
	CHECK(knob_indicator_model_step(&m, 0.6f, 0.0f, false, &geometry, &frame));
	CHECK(frame.frame_changed);
	CHECK_EQ(frame.y, 82);
	CHECK_EQ(frame.height, 4);
	CHECK_EQ(m.last_item_y, 82);
	CHECK_EQ(m.last_item_h, 4);
}

static void test_hide_and_reset(void)
{
	struct knob_indicator_model m;
	struct knob_indicator_frame frame;

	knob_indicator_model_init(&m, 0.0f);
	CHECK(knob_indicator_model_step(&m, 0.5f, 0.0f, false, &geometry, &frame));
	CHECK_EQ(frame.y, 79);
	CHECK_EQ(frame.height, 4);

	/* Hide keeps the last output so an identical frame is recognized. */
	knob_indicator_model_hide(&m, 2.0f);
	CHECK(!m.visible);
	CHECK_NEAR(m.position_zero, 2.0f, 0.0);
	CHECK_EQ(m.last_item_y, 79);
	CHECK_EQ(m.last_item_h, 4);

	/* Hidden and below threshold reports no change. */
	CHECK(!knob_indicator_model_step(&m, 2.1f, 0.0f, false, &geometry, &frame));
	CHECK(!m.visible);
	CHECK(!frame.visible);
	CHECK(!frame.visibility_changed);
	CHECK(!frame.frame_changed);

	/* New visible frame from the new position_zero. */
	CHECK(knob_indicator_model_step(&m, 2.2f, 0.0f, false, &geometry, &frame));
	CHECK(m.visible);
	CHECK(frame.visible);
	CHECK(frame.visibility_changed);
	CHECK(frame.frame_changed);
	CHECK_EQ(frame.y, 68);
	CHECK_EQ(frame.height, 4);

	/*
	 * Become visible again with the same pixel frame as the last output:
	 * visibility changes, but the frame itself is suppressed.
	 */
	knob_indicator_model_hide(&m, 2.0f);
	CHECK(knob_indicator_model_step(&m, 2.2f, 0.0f, false, &geometry, &frame));
	CHECK(m.visible);
	CHECK(frame.visible);
	CHECK(frame.visibility_changed);
	CHECK(!frame.frame_changed);
	CHECK_EQ(frame.y, 68);
	CHECK_EQ(frame.height, 4);
	CHECK_EQ(m.last_item_y, 68);
	CHECK_EQ(m.last_item_h, 4);

	/* Init resets visibility, position_zero, and last outputs. */
	knob_indicator_model_init(&m, 0.5f);
	CHECK(!m.visible);
	CHECK_NEAR(m.position_zero, 0.5f, 0.0);
	CHECK_EQ(m.last_item_y, 0);
	CHECK_EQ(m.last_item_h, 0);
	CHECK(!knob_indicator_model_step(&m, 0.6f, 0.0f, false, &geometry, &frame));
	CHECK(!m.visible);
}

int main(void)
{
	test_init_state();
	test_visibility_threshold();
	test_relative_movement();
	test_absolute_mode();
	test_clamping();
	test_tail_height();
	test_integer_truncation();
	test_suppression_and_update();
	test_hide_and_reset();

	TEST_RETURN();
}
