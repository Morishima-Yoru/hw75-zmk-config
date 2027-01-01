/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <knob/drivers/knob.h>

#include <app/knob_text.h>

#define KNOB_PREF_NAME_LEN 16
#define KNOB_PREF_LABEL_LEN KNOB_TEXT_LABEL_LEN

#define KNOB_PREF_ICON_MIN KNOB_TEXT_ICON_MIN
#define KNOB_PREF_ICON_MAX KNOB_TEXT_ICON_MAX
#define KNOB_PREF_ICON_DEFAULT KNOB_TEXT_ICON_DEFAULT

enum knob_function_kind {
	KNOB_FUNCTION_LAYER = 0,
	KNOB_FUNCTION_KEYBIND = 1,
};

struct knob_pref {
	bool active;
	char name[KNOB_PREF_NAME_LEN];
	enum knob_mode mode;
	int ppr;
	float torque_limit;
	uint32_t key_up;
	uint32_t key_down;
	char label[KNOB_PREF_LABEL_LEN];
	uint32_t icon;
};

bool knob_app_get_demo(void);
void knob_app_set_demo(bool demo);

uint8_t knob_app_layer_count(void);
enum knob_function_kind knob_app_get_function_kind(uint8_t layer_id);
uint32_t knob_app_get_keybind_key(bool clockwise);
uint32_t knob_app_get_keybind_raw_key(bool clockwise);
uint32_t knob_app_qmk_keycode_to_zmk(uint32_t code);
bool knob_app_keycode_valid(uint32_t code);
bool knob_app_label_valid(const char *label);
bool knob_app_icon_valid(uint32_t icon);
bool knob_app_is_layer_disabled(uint8_t layer_id);
const uint8_t *knob_app_get_layer_order(void);
int knob_app_set_layout(const uint8_t *order, uint8_t order_count, const uint8_t *disabled,
			uint8_t disabled_count);

int knob_app_get_prefs(const struct knob_pref **prefs, const char ***names);
const struct knob_pref *knob_app_get_pref(uint8_t layer_id);
void knob_app_set_pref(uint8_t layer_id, struct knob_pref *pref);
void knob_app_reset_pref(uint8_t layer_id);
