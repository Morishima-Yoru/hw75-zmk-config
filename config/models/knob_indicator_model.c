/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/knob_indicator_model.h>

#define KNOB_INDICATOR_MODEL_MINIMUM_MOVEMENT 0.2f
#define KNOB_INDICATOR_MODEL_TAIL_SCALE 10
#define KNOB_INDICATOR_MODEL_TAIL_THRESHOLD 4.0f

static float abs_float(float value)
{
	return value > 0.0f ? value : -value;
}

void knob_indicator_model_init(struct knob_indicator_model *m, float current_angle)
{
	m->visible = false;
	m->position_zero = current_angle;
	m->last_item_y = 0;
	m->last_item_h = 0;
}

void knob_indicator_model_hide(struct knob_indicator_model *m, float current_angle)
{
	m->visible = false;
	m->position_zero = current_angle;
}

bool knob_indicator_model_step(struct knob_indicator_model *m, float current_angle,
			       float target_voltage, bool absolute_zero,
			       const struct knob_indicator_geometry *geometry,
			       struct knob_indicator_frame *out)
{
	struct knob_indicator_frame frame = {
		.visible = m->visible,
		.visibility_changed = false,
		.frame_changed = false,
		.y = m->last_item_y,
		.height = m->last_item_h,
	};

	float dp = current_angle - m->position_zero;

	if (!m->visible) {
		if (abs_float(dp) >= KNOB_INDICATOR_MODEL_MINIMUM_MOVEMENT) {
			m->visible = true;
			frame.visible = true;
			frame.visibility_changed = true;
		} else {
			*out = frame;
			return false;
		}
	}

	if (absolute_zero) {
		dp = current_angle - KNOB_INDICATOR_MODEL_PI;
	}

	float item_h = (float)geometry->indicator_h;
	float item_y = (float)geometry->track_h / 2.0f;

	if (dp < -KNOB_INDICATOR_MODEL_PI_2) {
		dp = -KNOB_INDICATOR_MODEL_PI_2;
		m->position_zero = current_angle - dp;
	} else if (dp > KNOB_INDICATOR_MODEL_PI_2) {
		dp = KNOB_INDICATOR_MODEL_PI_2;
		m->position_zero = current_angle - dp;
	}

	item_y += dp / KNOB_INDICATOR_MODEL_PI_2 * (float)geometry->track_h / 2.0f;

	float tail_h = KNOB_INDICATOR_MODEL_TAIL_SCALE * target_voltage;
	tail_h = abs_float(tail_h);
	if (tail_h > KNOB_INDICATOR_MODEL_TAIL_THRESHOLD) {
		item_h += tail_h;
		item_y -= tail_h / 2.0f;
	}

	int fin_item_y = (int)(geometry->margin + item_y - geometry->indicator_h / 2.0f);
	int fin_item_h = (int)item_h;
	bool frame_changed = fin_item_y != m->last_item_y || fin_item_h != m->last_item_h;

	if (frame_changed) {
		m->last_item_y = fin_item_y;
		m->last_item_h = fin_item_h;
		frame.frame_changed = true;
	}

	frame.y = fin_item_y;
	frame.height = fin_item_h;
	*out = frame;

	return frame.visibility_changed || frame_changed;
}
