/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_behavior_keybind_key_press

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/behavior.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>

#include <app/hid_mouse.h>

#include "knob_app.h"

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

static void keybind_handle(bool clockwise, bool pressed, int64_t timestamp)
{
	uint32_t raw = knob_app_get_keybind_raw_key(clockwise);

	if (raw == 0) {
		return;
	}

#if defined(CONFIG_HW75_HID_MOUSE)
	if (hid_mouse_is_mouse_key(raw)) {
		int ret = hid_mouse_key_report(raw, pressed);

		if (ret != 0) {
			LOG_DBG("Mouse report for key 0x%x failed: %d", raw, ret);
		}
		return;
	}
#endif

	uint32_t key = knob_app_qmk_keycode_to_zmk(raw);
	if (key != 0) {
		ZMK_EVENT_RAISE(zmk_keycode_state_changed_from_encoded(key, pressed, timestamp));
	}
}

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
				     struct zmk_behavior_binding_event event)
{
	keybind_handle(binding->param1 != 0, true, event.timestamp);
	return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
				      struct zmk_behavior_binding_event event)
{
	keybind_handle(binding->param1 != 0, false, event.timestamp);
	return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_keybind_driver_api = {
	.binding_pressed = on_keymap_binding_pressed,
	.binding_released = on_keymap_binding_released,
};

static int behavior_keybind_init(const struct device *dev)
{
	ARG_UNUSED(dev);
	return 0;
}

DEVICE_DT_INST_DEFINE(0, behavior_keybind_init, NULL, NULL, NULL, APPLICATION,
		      CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_keybind_driver_api);

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
