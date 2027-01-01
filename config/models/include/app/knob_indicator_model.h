/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>

#define KNOB_INDICATOR_MODEL_PI 3.14159265358979f
#define KNOB_INDICATOR_MODEL_PI_2 (KNOB_INDICATOR_MODEL_PI / 2.0f)
#define KNOB_INDICATOR_MODEL_MINIMUM_MOVEMENT 0.2f
#define KNOB_INDICATOR_MODEL_TAIL_SCALE 10
#define KNOB_INDICATOR_MODEL_TAIL_THRESHOLD 4.0f

struct knob_indicator_geometry {
	int margin;
	int indicator_h;
	int track_h;
};

struct knob_indicator_model {
	bool visible;
	float position_zero;
	int last_item_y;
	int last_item_h;
};

struct knob_indicator_frame {
	bool visible;
	bool visibility_changed;
	bool frame_changed;
	int y;
	int height;
};

void knob_indicator_model_init(struct knob_indicator_model *m, float current_angle);
void knob_indicator_model_hide(struct knob_indicator_model *m, float current_angle);

/*
 * Advance the indicator from the current motor state. Returns true when the
 * visibility or pixel frame changed and writes the resulting frame to *out.
 */
bool knob_indicator_model_step(struct knob_indicator_model *m, float current_angle,
			       float target_voltage, bool absolute_zero,
			       const struct knob_indicator_geometry *geometry,
			       struct knob_indicator_frame *out);
