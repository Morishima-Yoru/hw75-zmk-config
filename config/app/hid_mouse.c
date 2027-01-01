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
#include <app/qmk_keycode.h>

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

bool hid_mouse_is_mouse_key(uint32_t qmk_code)
{
	return qmk_keycode_is_mouse(qmk_code);
}

int hid_mouse_key_report(uint32_t qmk_code, bool pressed)
{
	struct qmk_mouse_key key;

	if (!qmk_mouse_key_decode(qmk_code, &key)) {
		return -ENOTSUP;
	}

	if (key.action == QMK_MOUSE_ACTION_UNSUPPORTED) {
		return -ENOTSUP;
	}
	if (hid_dev == NULL) {
		return -ENODEV;
	}

	uint8_t report[] = { hid_mouse_buttons, 0x00, 0x00, 0x00 };

	switch (key.action) {
	case QMK_MOUSE_ACTION_MOVE:
		if (pressed) {
			report[1] = (uint8_t)key.x;
			report[2] = (uint8_t)key.y;
		}
		break;
	case QMK_MOUSE_ACTION_BUTTON: {
		uint8_t bit = (uint8_t)(1U << (key.button - 1));

		if (pressed) {
			hid_mouse_buttons |= bit;
		} else {
			hid_mouse_buttons &= (uint8_t)~bit;
		}
		report[0] = hid_mouse_buttons;
		break;
	}
	case QMK_MOUSE_ACTION_WHEEL:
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
