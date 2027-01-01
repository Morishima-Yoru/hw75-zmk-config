/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <stdbool.h>
#include <stdint.h>

#include <dt-bindings/zmk/hid_usage.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include <dt-bindings/zmk/modifiers.h>

#include <app/qmk_keycode.h>

bool qmk_mouse_key_decode(uint32_t qmk_code, struct qmk_mouse_key *key)
{
	*key = (struct qmk_mouse_key){0};

	switch (qmk_code) {
	case 0xCD:
	case 0xF0:
		key->action = QMK_MOUSE_ACTION_MOVE;
		key->y = -1;
		return true;
	case 0xCE:
	case 0xF1:
		key->action = QMK_MOUSE_ACTION_MOVE;
		key->y = 1;
		return true;
	case 0xCF:
	case 0xF2:
		key->action = QMK_MOUSE_ACTION_MOVE;
		key->x = -1;
		return true;
	case 0xD0:
	case 0xF3:
		key->action = QMK_MOUSE_ACTION_MOVE;
		key->x = 1;
		return true;
	case 0xD1:
	case 0xF4:
		key->action = QMK_MOUSE_ACTION_BUTTON;
		key->button = 1;
		return true;
	case 0xD2:
	case 0xF5:
		key->action = QMK_MOUSE_ACTION_BUTTON;
		key->button = 2;
		return true;
	case 0xD3:
	case 0xF6:
		key->action = QMK_MOUSE_ACTION_BUTTON;
		key->button = 3;
		return true;
	case 0xD4:
	case 0xF7:
		key->action = QMK_MOUSE_ACTION_BUTTON;
		key->button = 4;
		return true;
	case 0xD5:
	case 0xF8:
		key->action = QMK_MOUSE_ACTION_BUTTON;
		key->button = 5;
		return true;
	case 0xD6:
		key->action = QMK_MOUSE_ACTION_BUTTON;
		key->button = 6;
		return true;
	case 0xD7:
		key->action = QMK_MOUSE_ACTION_BUTTON;
		key->button = 7;
		return true;
	case 0xD8:
		key->action = QMK_MOUSE_ACTION_BUTTON;
		key->button = 8;
		return true;
	case 0xD9:
	case 0xF9:
		key->action = QMK_MOUSE_ACTION_WHEEL;
		key->wheel = 1;
		return true;
	case 0xDA:
	case 0xFA:
		key->action = QMK_MOUSE_ACTION_WHEEL;
		key->wheel = -1;
		return true;
	case 0xDB:
	case 0xDC:
	case 0xDD:
	case 0xDE:
	case 0xDF:
	case 0xFB:
	case 0xFC:
	case 0xFD:
	case 0xFE:
	case 0xFF:
		key->action = QMK_MOUSE_ACTION_UNSUPPORTED;
		return true;
	default:
		return false;
	}
}

bool qmk_keycode_is_mouse(uint32_t qmk_code)
{
	struct qmk_mouse_key key;

	return qmk_mouse_key_decode(qmk_code, &key) &&
	       key.action != QMK_MOUSE_ACTION_UNSUPPORTED;
}

static bool qmk_consumer_usage(uint8_t code, uint16_t *usage)
{
	switch (code) {
	case 0xA5:
		*usage = HID_USAGE_CONSUMER_POWER;
		return true;
	case 0xA6:
		*usage = HID_USAGE_CONSUMER_SLEEP;
		return true;
	case 0xA8:
		*usage = HID_USAGE_CONSUMER_MUTE;
		return true;
	case 0xA9:
		*usage = HID_USAGE_CONSUMER_VOLUME_INCREMENT;
		return true;
	case 0xAA:
		*usage = HID_USAGE_CONSUMER_VOLUME_DECREMENT;
		return true;
	case 0xAB:
		*usage = HID_USAGE_CONSUMER_SCAN_NEXT_TRACK;
		return true;
	case 0xAC:
		*usage = HID_USAGE_CONSUMER_SCAN_PREVIOUS_TRACK;
		return true;
	case 0xAD:
		*usage = HID_USAGE_CONSUMER_STOP;
		return true;
	case 0xAE:
		*usage = HID_USAGE_CONSUMER_PLAY_PAUSE;
		return true;
	case 0xB0:
		*usage = HID_USAGE_CONSUMER_EJECT;
		return true;
	case 0xBB:
		*usage = HID_USAGE_CONSUMER_FAST_FORWARD;
		return true;
	case 0xBC:
		*usage = HID_USAGE_CONSUMER_REWIND;
		return true;
	case 0xBD:
		*usage = HID_USAGE_CONSUMER_DISPLAY_BRIGHTNESS_INCREMENT;
		return true;
	case 0xBE:
		*usage = HID_USAGE_CONSUMER_DISPLAY_BRIGHTNESS_DECREMENT;
		return true;
	default:
		return false;
	}
}

uint32_t qmk_keycode_to_zmk(uint32_t code)
{
	if (code == 0 || code > 0x1FFF || qmk_keycode_is_mouse(code)) {
		return 0;
	}

	uint8_t qmk_mods = (code >> 8) & 0x1F;
	uint8_t zmk_mods = 0;

	if (qmk_mods != 0) {
		if (qmk_mods & 0x10) {
			zmk_mods = (qmk_mods & 0x0F) << 4;
		} else {
			zmk_mods = qmk_mods;
		}
	}

	uint8_t base = code & 0xFF;
	uint16_t page = HID_USAGE_KEY;
	uint16_t usage = base;
	bool valid = (base >= 0x04 && base <= 0xA4) || (base >= 0xE0 && base <= 0xE7);

	if (!valid) {
		valid = qmk_consumer_usage(base, &usage);
		if (valid) {
			page = HID_USAGE_CONSUMER;
		}
	}

	if (!valid) {
		return 0;
	}

	uint32_t encoded = ZMK_HID_USAGE(page, usage);
	if (zmk_mods != 0) {
		encoded = APPLY_MODS(zmk_mods, encoded);
	}
	return encoded;
}
