/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <app/knob_text.h>

#define KNOB_PREF_NAME_LEN 16U
#define KNOB_PREF_LABEL_LEN KNOB_TEXT_LABEL_LEN
#define KNOB_SETTINGS_MODE_MAX 7U /* KNOB_SWITCH */

#define KNOB_SETTINGS_PREF_V1_SIZE 28U
#define KNOB_SETTINGS_PREF_V2_SIZE 36U
#define KNOB_SETTINGS_PREF_SIZE 72U

struct knob_pref {
	bool active;
	char name[KNOB_PREF_NAME_LEN];
	uint8_t mode;
	int32_t ppr;
	float torque_limit;
	uint32_t key_up;
	uint32_t key_down;
	char label[KNOB_PREF_LABEL_LEN];
	uint32_t icon;
};

struct knob_settings_pref_v1 {
	bool active;
	char name[KNOB_PREF_NAME_LEN];
	uint8_t mode;
	int32_t ppr;
	float torque_limit;
};

struct knob_settings_pref_v2 {
	bool active;
	char name[KNOB_PREF_NAME_LEN];
	uint8_t mode;
	int32_t ppr;
	float torque_limit;
	uint32_t key_up;
	uint32_t key_down;
};

enum knob_settings_layout_result {
	KNOB_SETTINGS_LAYOUT_CURRENT = 0,
	KNOB_SETTINGS_LAYOUT_MIGRATED_V1,
	KNOB_SETTINGS_LAYOUT_MIGRATED_V2,
	KNOB_SETTINGS_LAYOUT_INVALID_SIZE,
	KNOB_SETTINGS_LAYOUT_INVALID_DATA,
};

enum knob_settings_prefs_result {
	KNOB_SETTINGS_PREFS_CURRENT = 0,
	KNOB_SETTINGS_PREFS_MIGRATED_V1,
	KNOB_SETTINGS_PREFS_MIGRATED_V2,
	KNOB_SETTINGS_PREFS_INVALID_SIZE,
};

struct knob_pref_update {
	bool has_mode;
	uint32_t mode;
	bool has_ppr;
	uint32_t ppr;
	bool has_torque_limit;
	float torque_limit;
	bool has_label;
	const char *label;
	bool has_icon;
	uint32_t icon;
	bool has_key_up;
	uint32_t key_up;
	bool has_key_down;
	uint32_t key_down;
	/*
	 * Leave pref->active unchanged on success instead of activating the
	 * preference.
	 */
	bool preserve_active;
};

/*
 * Decodes a versioned knob layout record into order/disabled (migrating v1/v2).
 * Outputs and keep_layer are untouched unless the result is CURRENT or MIGRATED_*.
 * Invalid arguments are reported as INVALID_SIZE; keep_layer may be NULL.
 */
enum knob_settings_layout_result
knob_settings_layout_decode(const uint8_t *data, size_t len, uint8_t *order, uint8_t *disabled,
			    uint8_t layers, uint8_t legacy_layers, uint8_t *keep_layer);

/*
 * Decodes versioned knob prefs into defaults in place. Each migrated record starts
 * from its target layer's default; if several records target one layer, the last
 * active record wins. Invalid arguments return INVALID_SIZE without touching prefs.
 */
enum knob_settings_prefs_result
knob_settings_prefs_decode(const uint8_t *data, size_t len, struct knob_pref *prefs,
			   uint8_t layers, uint8_t legacy_layers, bool allow_mouse);

bool knob_settings_keycode_valid(uint32_t code, bool allow_mouse);

/*
 * Applies a preference update atomically: on any invalid field it returns false
 * and leaves *pref untouched; on success it commits all fields and sets active
 * unless update->preserve_active is set.
 */
bool knob_settings_pref_update(struct knob_pref *pref, const struct knob_pref_update *update,
			       const float *default_torque_limits, uint8_t limit_count,
			       bool allow_mouse);
