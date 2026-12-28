/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include "handler.h"
#include "usb_comm.pb.h"

#include <app/screen_app.h>
#include <app/screen_config.h>
#include <app/screen_power.h>
#include <app/vu_meter.h>
#include <app/vu_style.h>

static void fill_screen_config(usb_comm_ScreenConfig *res)
{
	struct app_screen_config cfg = screen_config_get();

	res->long_press_ms = cfg.long_press_ms;
	res->has_long_press_ms = true;
	res->heat_half_life_ms = cfg.heat_half_life_ms;
	res->has_heat_half_life_ms = true;
	res->wpm_window_s = cfg.wpm_window_s;
	res->has_wpm_window_s = true;
	res->page = screen_config_page_get();
	res->has_page = true;
	res->vu_style_id = vu_style_id();
	res->has_vu_style_id = true;
	res->language = screen_config_language_get();
	res->has_language = true;
}

static bool handle_screen_get_config(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				     const void *bytes, uint32_t bytes_len)
{
	ARG_UNUSED(h2d);
	ARG_UNUSED(bytes);
	ARG_UNUSED(bytes_len);

	fill_screen_config(&d2h->payload.screen_config_result);
	return true;
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_SCREEN_GET_CONFIG,
			usb_comm_MessageD2H_screen_config_result_tag, handle_screen_get_config);

static bool handle_screen_set_config(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				     const void *bytes, uint32_t bytes_len)
{
	const usb_comm_ScreenConfig *req = &h2d->payload.screen_config;
	struct app_screen_config cfg = screen_config_get();
	bool cfg_changed = false;

	ARG_UNUSED(bytes);
	ARG_UNUSED(bytes_len);

	if (req->has_long_press_ms) {
		if (req->long_press_ms < APP_SCREEN_LONG_PRESS_MS_MIN ||
		    req->long_press_ms > APP_SCREEN_LONG_PRESS_MS_MAX) {
			return false;
		}
		cfg.long_press_ms = (uint16_t)req->long_press_ms;
		cfg_changed = true;
	}

	if (req->has_heat_half_life_ms) {
		if (req->heat_half_life_ms < APP_SCREEN_HEAT_HALF_LIFE_MS_MIN ||
		    req->heat_half_life_ms > APP_SCREEN_HEAT_HALF_LIFE_MS_MAX) {
			return false;
		}
		cfg.heat_half_life_ms = (uint16_t)req->heat_half_life_ms;
		cfg_changed = true;
	}

	if (req->has_wpm_window_s) {
		if (req->wpm_window_s < APP_SCREEN_WPM_WINDOW_S_MIN ||
		    req->wpm_window_s > APP_SCREEN_WPM_WINDOW_S_MAX) {
			return false;
		}
		cfg.wpm_window_s = (uint16_t)req->wpm_window_s;
		cfg_changed = true;
	}

	if (req->has_page && req->page >= APP_SCREEN_PAGE_COUNT) {
		return false;
	}

	if (req->has_language && req->language >= APP_SCREEN_LANGUAGE_COUNT) {
		return false;
	}

	if (cfg_changed && screen_config_set(&cfg) != 0) {
		return false;
	}

	if (cfg_changed) {
		screen_power_note_activity();
	}

	if (req->has_page) {
		screen_app_set_page((uint8_t)req->page);
	}

	if (req->has_language) {
		uint8_t previous = screen_config_language_get();

		if (screen_config_language_set((uint8_t)req->language) != 0) {
			return false;
		}
		if (previous != (uint8_t)req->language) {
			screen_app_refresh_language();
		}
	}

	fill_screen_config(&d2h->payload.screen_config_result);
	return true;
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_SCREEN_SET_CONFIG,
			usb_comm_MessageD2H_screen_config_result_tag, handle_screen_set_config);

static bool handle_screen_set_vu_style(const usb_comm_MessageH2D *h2d,
				       usb_comm_MessageD2H *d2h, const void *bytes,
				       uint32_t bytes_len)
{
	const usb_comm_VuStyle *req = &h2d->payload.vu_style;
	usb_comm_VuStyle *res = &d2h->payload.vu_style_result;

	res->id = req->id;

	if (bytes == NULL || bytes_len == 0 || bytes_len > APP_VU_STYLE_MAX_PROGRAM_SIZE) {
		return false;
	}

	if (vu_style_set(req->id, bytes, bytes_len) != 0) {
		return false;
	}

	vu_meter_on_style_changed();
	screen_power_note_activity();
	return true;
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_SCREEN_SET_VU_STYLE,
			usb_comm_MessageD2H_vu_style_result_tag, handle_screen_set_vu_style);
