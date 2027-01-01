/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_power_model.h>

bool screen_power_model_init(struct screen_power_model *m, int64_t now_ms)
{
	if (m->initialized) {
		return false;
	}

	m->initialized = true;
	m->blanked = false;
	m->last_activity_ms = now_ms;

	return true;
}

bool screen_power_model_note_activity(struct screen_power_model *m, int64_t now_ms, bool *wake)
{
	if (!m->initialized) {
		*wake = false;
		return false;
	}

	m->last_activity_ms = now_ms;
	*wake = m->blanked;

	return true;
}

bool screen_power_model_take_blank(struct screen_power_model *m, int64_t now_ms)
{
	if (!m->initialized || m->blanked) {
		return false;
	}

	if (now_ms - m->last_activity_ms < (int64_t)SCREEN_POWER_MODEL_IDLE_TIMEOUT_MS) {
		return false;
	}

	m->blanked = true;

	return true;
}

bool screen_power_model_take_wake(struct screen_power_model *m)
{
	if (!m->initialized || !m->blanked) {
		return false;
	}

	m->blanked = false;

	return true;
}
