/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <errno.h>
#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zephyr/usb/usb_device.h>
#include <zephyr/usb/class/usb_hid.h>

#include <zmk/usb.h>

#include <app/hid_mouse.h>

static const uint8_t hid_mouse_report_desc[] = HID_MOUSE_REPORT_DESC(8);

static const struct device *hid_dev;
static uint8_t hid_mouse_buttons;

static K_SEM_DEFINE(hid_sem, 1, 1);

static void in_ready_cb(const struct device *dev)
{
	ARG_UNUSED(dev);
	k_sem_give(&hid_sem);
}

static const struct hid_ops ops = {
	.int_in_ready = in_ready_cb,
};

static int hid_mouse_send_report(const uint8_t *report, size_t len)
{
	switch (zmk_usb_get_status()) {
	case USB_DC_SUSPEND:
		return usb_wakeup_request();
	case USB_DC_ERROR:
	case USB_DC_RESET:
	case USB_DC_DISCONNECTED:
	case USB_DC_UNKNOWN:
		return -ENODEV;
	default:
		k_sem_take(&hid_sem, K_MSEC(30));
		int err = hid_int_ep_write(hid_dev, report, len, NULL);

		if (err) {
			k_sem_give(&hid_sem);
		}

		return err;
	}
}

int hid_mouse_wheel_report(int direction, bool pressed)
{
	uint8_t val = pressed ? (uint8_t)(direction & 0xFF) : 0x00;

	uint8_t report[] = { hid_mouse_buttons, 0x00, 0x00, val };
	if (hid_dev == NULL) {
		return -ENODEV;
	}
	return hid_mouse_send_report(report, sizeof(report));
}

enum hid_mouse_action {
	HID_MOUSE_ACTION_MOVE,
	HID_MOUSE_ACTION_BUTTON,
	HID_MOUSE_ACTION_WHEEL,
	HID_MOUSE_ACTION_UNSUPPORTED,
};

struct hid_mouse_key {
	enum hid_mouse_action action;
	int8_t x;
	int8_t y;
	int8_t wheel;
	uint8_t button;
};

static bool hid_mouse_decode_key(uint32_t qmk_code, struct hid_mouse_key *key)
{
	*key = (struct hid_mouse_key){0};

	switch (qmk_code) {
	case 0xCD:
	case 0xF0:
		key->action = HID_MOUSE_ACTION_MOVE;
		key->y = -1;
		return true;
	case 0xCE:
	case 0xF1:
		key->action = HID_MOUSE_ACTION_MOVE;
		key->y = 1;
		return true;
	case 0xCF:
	case 0xF2:
		key->action = HID_MOUSE_ACTION_MOVE;
		key->x = -1;
		return true;
	case 0xD0:
	case 0xF3:
		key->action = HID_MOUSE_ACTION_MOVE;
		key->x = 1;
		return true;
	case 0xD1:
	case 0xF4:
		key->action = HID_MOUSE_ACTION_BUTTON;
		key->button = 1;
		return true;
	case 0xD2:
	case 0xF5:
		key->action = HID_MOUSE_ACTION_BUTTON;
		key->button = 2;
		return true;
	case 0xD3:
	case 0xF6:
		key->action = HID_MOUSE_ACTION_BUTTON;
		key->button = 3;
		return true;
	case 0xD4:
	case 0xF7:
		key->action = HID_MOUSE_ACTION_BUTTON;
		key->button = 4;
		return true;
	case 0xD5:
	case 0xF8:
		key->action = HID_MOUSE_ACTION_BUTTON;
		key->button = 5;
		return true;
	case 0xD6:
		key->action = HID_MOUSE_ACTION_BUTTON;
		key->button = 6;
		return true;
	case 0xD7:
		key->action = HID_MOUSE_ACTION_BUTTON;
		key->button = 7;
		return true;
	case 0xD8:
		key->action = HID_MOUSE_ACTION_BUTTON;
		key->button = 8;
		return true;
	case 0xD9:
	case 0xF9:
		key->action = HID_MOUSE_ACTION_WHEEL;
		key->wheel = 1;
		return true;
	case 0xDA:
	case 0xFA:
		key->action = HID_MOUSE_ACTION_WHEEL;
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
		key->action = HID_MOUSE_ACTION_UNSUPPORTED;
		return true;
	default:
		return false;
	}
}

bool hid_mouse_is_mouse_key(uint32_t qmk_code)
{
	struct hid_mouse_key key;

	return hid_mouse_decode_key(qmk_code, &key) &&
	       key.action != HID_MOUSE_ACTION_UNSUPPORTED;
}

int hid_mouse_key_report(uint32_t qmk_code, bool pressed)
{
	struct hid_mouse_key key;

	if (!hid_mouse_decode_key(qmk_code, &key)) {
		return -ENOTSUP;
	}

	if (key.action == HID_MOUSE_ACTION_UNSUPPORTED) {
		return -ENOTSUP;
	}
	if (hid_dev == NULL) {
		return -ENODEV;
	}

	uint8_t report[] = { hid_mouse_buttons, 0x00, 0x00, 0x00 };

	switch (key.action) {
	case HID_MOUSE_ACTION_MOVE:
		if (pressed) {
			report[1] = (uint8_t)key.x;
			report[2] = (uint8_t)key.y;
		}
		break;
	case HID_MOUSE_ACTION_BUTTON: {
		uint8_t bit = (uint8_t)(1U << (key.button - 1));

		if (pressed) {
			hid_mouse_buttons |= bit;
		} else {
			hid_mouse_buttons &= (uint8_t)~bit;
		}
		report[0] = hid_mouse_buttons;
		break;
	}
	case HID_MOUSE_ACTION_WHEEL:
		if (pressed) {
			report[3] = (uint8_t)key.wheel;
		}
		break;
	default:
		return -EINVAL;
	}

	return hid_mouse_send_report(report, sizeof(report));
}

int hid_mouse_init(const struct device *dev)
{
	ARG_UNUSED(dev);

	hid_mouse_buttons = 0;
	hid_dev = device_get_binding(CONFIG_HW75_HID_MOUSE_DEVICE_NAME);
	if (hid_dev == NULL) {
		LOG_ERR("Unable to locate HID device");
		return -ENODEV;
	}

	usb_hid_register_device(hid_dev, hid_mouse_report_desc, sizeof(hid_mouse_report_desc),
				&ops);
	usb_hid_init(hid_dev);

	return 0;
}

SYS_INIT(hid_mouse_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
