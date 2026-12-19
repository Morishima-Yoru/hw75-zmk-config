/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <knob/drivers/knob.h>

#define KNOB_PREF_NAME_LEN 16

struct knob_pref {
	bool active;
	char name[KNOB_PREF_NAME_LEN];
	enum knob_mode mode;
	int ppr;
	float torque_limit;
};

bool knob_app_get_demo(void);
void knob_app_set_demo(bool demo);

uint8_t knob_app_layer_count(void);
bool knob_app_is_layer_disabled(uint8_t layer_id);
const uint8_t *knob_app_get_layer_order(void);
int knob_app_set_layout(const uint8_t *order, uint8_t order_count, const uint8_t *disabled,
			uint8_t disabled_count);

int knob_app_get_prefs(const struct knob_pref **prefs, const char ***names);
const struct knob_pref *knob_app_get_pref(uint8_t layer_id);
void knob_app_set_pref(uint8_t layer_id, struct knob_pref *pref);
void knob_app_reset_pref(uint8_t layer_id);
