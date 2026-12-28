/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>

#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/hid_usage.h>
#include <dt-bindings/zmk/hid_usage_pages.h>

#include "report.h"

static bool is_counted_key(const struct zmk_keycode_state_changed *ev)
{
	if (!ev->state || ev->usage_page != HID_USAGE_KEY) {
		return false;
	}

	switch (ev->keycode) {
	case HID_USAGE_KEY_KEYBOARD_UPARROW:
	case HID_USAGE_KEY_KEYBOARD_DOWNARROW:
	case HID_USAGE_KEY_KEYBOARD_LEFTARROW:
	case HID_USAGE_KEY_KEYBOARD_RIGHTARROW:
		return false;
	default:
		return true;
	}
}

static int report_key_typed_listener(const zmk_event_t *eh)
{
	const struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);

	if (ev == NULL || !is_counted_key(ev)) {
		return ZMK_EV_EVENT_BUBBLE;
	}

	uart_comm_MessageK2D k2d = uart_comm_MessageK2D_init_zero;
	k2d.action = uart_comm_Action_KEY_TYPED;
	k2d.which_payload = uart_comm_MessageK2D_key_typed_tag;
	k2d.payload.key_typed.count = 1;

	uart_comm_report(&k2d);

	return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(report_key_typed, report_key_typed_listener);
ZMK_SUBSCRIPTION(report_key_typed, zmk_keycode_state_changed);
