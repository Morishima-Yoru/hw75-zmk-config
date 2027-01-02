/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include "handler.h"
#include "usb_comm.pb.h"

#include <zmk/rgb_underglow.h>
#include <app/indicator.h>
#include <app/indicator_settings.h>

#define RGB_UNDERGLOW_SPEED_MIN 1U
#define RGB_UNDERGLOW_SPEED_MAX 5U

static bool handle_rgb_get_state(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				 const void *bytes, uint32_t bytes_len);

static bool handle_rgb_control(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
			       const void *bytes, uint32_t bytes_len)
{
	const usb_comm_RgbControl *req = &h2d->payload.rgb_control;

	switch (req->command) {
	case usb_comm_RgbControl_Command_RGB_ON:
		zmk_rgb_underglow_on();
		break;
	case usb_comm_RgbControl_Command_RGB_OFF:
		zmk_rgb_underglow_off();
		break;
	case usb_comm_RgbControl_Command_RGB_HUI:
		zmk_rgb_underglow_change_hue(1);
		break;
	case usb_comm_RgbControl_Command_RGB_HUD:
		zmk_rgb_underglow_change_hue(-1);
		break;
	case usb_comm_RgbControl_Command_RGB_SAI:
		zmk_rgb_underglow_change_sat(1);
		break;
	case usb_comm_RgbControl_Command_RGB_SAD:
		zmk_rgb_underglow_change_sat(-1);
		break;
	case usb_comm_RgbControl_Command_RGB_BRI:
		zmk_rgb_underglow_change_brt(1);
		break;
	case usb_comm_RgbControl_Command_RGB_BRD:
		zmk_rgb_underglow_change_brt(-1);
		break;
	case usb_comm_RgbControl_Command_RGB_SPI:
		zmk_rgb_underglow_change_spd(1);
		break;
	case usb_comm_RgbControl_Command_RGB_SPD:
		zmk_rgb_underglow_change_spd(-1);
		break;
	case usb_comm_RgbControl_Command_RGB_EFF:
		zmk_rgb_underglow_cycle_effect(1);
		break;
	case usb_comm_RgbControl_Command_RGB_EFR:
		zmk_rgb_underglow_cycle_effect(-1);
		break;
	}

	return handle_rgb_get_state(h2d, d2h, NULL, 0);
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_RGB_CONTROL, usb_comm_MessageD2H_rgb_state_tag,
			handle_rgb_control);

static bool handle_rgb_get_state(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				 const void *bytes, uint32_t bytes_len)
{
	usb_comm_RgbState *res = &d2h->payload.rgb_state;
	uint8_t speed;

	if (zmk_rgb_underglow_get_state(&res->on) != 0) {
		return false;
	}

	if (zmk_rgb_underglow_get_speed(&speed) != 0) {
		return false;
	}

	struct zmk_led_hsb color = zmk_rgb_underglow_calc_hue(0);
	res->color.h = color.h;
	res->color.s = color.s;
	res->color.b = color.b;
	res->has_color = true;

	res->effect = zmk_rgb_underglow_calc_effect(0);
	res->has_effect = true;

	res->speed = speed;
	res->has_speed = true;

	return true;
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_RGB_GET_STATE, usb_comm_MessageD2H_rgb_state_tag,
			handle_rgb_get_state);

static bool handle_rgb_set_state(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				 const void *bytes, uint32_t bytes_len)
{
	const usb_comm_RgbState *req = &h2d->payload.rgb_state;

	if (req->has_speed &&
	    (req->speed < RGB_UNDERGLOW_SPEED_MIN || req->speed > RGB_UNDERGLOW_SPEED_MAX)) {
		return false;
	}

	if (req->on) {
		zmk_rgb_underglow_on();
	} else {
		zmk_rgb_underglow_off();
	}

	if (req->has_color) {
		zmk_rgb_underglow_set_hsb((struct zmk_led_hsb){
			.h = req->color.h,
			.s = req->color.s,
			.b = req->color.b,
		});
	}

	if (req->has_effect) {
		zmk_rgb_underglow_select_effect((int)req->effect);
	}

	if (req->has_speed && zmk_rgb_underglow_set_speed((uint8_t)req->speed) != 0) {
		return false;
	}

	return handle_rgb_get_state(h2d, d2h, bytes, bytes_len);
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_RGB_SET_STATE, usb_comm_MessageD2H_rgb_state_tag,
			handle_rgb_set_state);

static bool handle_rgb_get_indicator(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				     const void *bytes, uint32_t bytes_len)
{
	usb_comm_RgbIndicator *res = &d2h->payload.rgb_indicator;

	const struct indicator_settings *settings = indicator_get_settings();

	res->enable = settings->enable;
	res->has_enable = true;
	res->brightness = settings->brightness;
	res->has_brightness = true;
	res->hue = settings->hue;
	res->has_hue = true;
	res->saturation = settings->saturation;
	res->has_saturation = true;
	res->effect = (usb_comm_RgbState_Effect)settings->effect;
	res->has_effect = true;

	return true;
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_RGB_GET_INDICATOR, usb_comm_MessageD2H_rgb_indicator_tag,
			handle_rgb_get_indicator);

static bool handle_rgb_set_indicator(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				     const void *bytes, uint32_t bytes_len)
{
	const usb_comm_RgbIndicator *req = &h2d->payload.rgb_indicator;
	const struct indicator_settings_update update = {
		.has_brightness = req->has_brightness,
		.brightness = req->brightness,
		.has_hue = req->has_hue,
		.hue = req->hue,
		.has_saturation = req->has_saturation,
		.saturation = req->saturation,
		.has_effect = req->has_effect,
		.effect = (uint32_t)req->effect,
	};

	if (!indicator_settings_update_valid(&update)) {
		return false;
	}

	if (req->has_enable) {
		indicator_set_enable(req->enable);
	}
	if (req->has_brightness) {
		indicator_set_brightness((uint8_t)req->brightness);
	}
	if (req->has_hue) {
		indicator_set_hue((uint16_t)req->hue);
	}
	if (req->has_saturation) {
		indicator_set_saturation((uint8_t)req->saturation);
	}
	if (req->has_effect) {
		indicator_set_effect((uint8_t)req->effect);
	}

	return handle_rgb_get_indicator(h2d, d2h, bytes, bytes_len);
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_RGB_SET_INDICATOR, usb_comm_MessageD2H_rgb_indicator_tag,
			handle_rgb_set_indicator);
