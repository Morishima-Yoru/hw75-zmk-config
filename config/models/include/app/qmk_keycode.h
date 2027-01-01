/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

enum qmk_mouse_action {
	QMK_MOUSE_ACTION_MOVE = 0,
	QMK_MOUSE_ACTION_BUTTON,
	QMK_MOUSE_ACTION_WHEEL,
	QMK_MOUSE_ACTION_UNSUPPORTED,
};

struct qmk_mouse_key {
	enum qmk_mouse_action action;
	int8_t x;
	int8_t y;
	int8_t wheel;
	uint8_t button;
};

bool qmk_mouse_key_decode(uint32_t qmk_code, struct qmk_mouse_key *key);
bool qmk_keycode_is_mouse(uint32_t qmk_code);

uint32_t qmk_keycode_to_zmk(uint32_t qmk_code);
