/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include "handler.h"
#include "usb_comm.pb.h"

#include <app/screen_app.h>
#include <app/screen_config.h>
#include <app/screen_config_model.h>
#include <app/screen_power.h>
#include <app/vu_meter.h>
#include <app/vu_style.h>

static void fill_screen_config(usb_comm_ScreenConfig *res)
{
	struct app_screen_config cfg = screen_config_get();
	uint8_t order[APP_SCREEN_PAGE_COUNT];
	uint8_t disabled[APP_SCREEN_PAGE_COUNT];
	uint8_t disabled_count;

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

	screen_config_page_order_get(order);
	res->page_order_count = (pb_size_t)APP_SCREEN_PAGE_COUNT;
	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		res->page_order[i] = order[i];
	}

	disabled_count = screen_config_page_disabled_get(disabled);
	res->page_disabled_count = disabled_count;
	for (uint8_t i = 0; i < disabled_count; i++) {
		res->page_disabled[i] = disabled[i];
	}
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
	struct screen_config_request request = { 0 };
	struct screen_config_model_update update;
	struct app_screen_config cfg = screen_config_get();
	struct screen_pages pages;
	uint32_t count;

	ARG_UNUSED(bytes);
	ARG_UNUSED(bytes_len);

	request.has_long_press_ms = req->has_long_press_ms;
	request.long_press_ms = req->long_press_ms;
	request.has_heat_half_life_ms = req->has_heat_half_life_ms;
	request.heat_half_life_ms = req->heat_half_life_ms;
	request.has_wpm_window_s = req->has_wpm_window_s;
	request.wpm_window_s = req->wpm_window_s;
	request.has_page = req->has_page;
	request.page = req->page;
	request.has_language = req->has_language;
	request.language = req->language;
	request.page_order_count = req->page_order_count;
	request.page_disabled_count = req->page_disabled_count;

	count = req->page_order_count;
	if (count > APP_SCREEN_PAGE_COUNT) {
		count = APP_SCREEN_PAGE_COUNT;
	}
	for (uint32_t i = 0; i < count; i++) {
		request.page_order[i] = req->page_order[i];
	}

	count = req->page_disabled_count;
	if (count > APP_SCREEN_PAGE_COUNT) {
		count = APP_SCREEN_PAGE_COUNT;
	}
	for (uint32_t i = 0; i < count; i++) {
		request.page_disabled[i] = req->page_disabled[i];
	}

	screen_config_pages_get(&pages);

	if (!screen_config_model_apply_update(&request, &cfg, &pages, &update)) {
		return false;
	}

	if (update.config_changed && screen_config_set(&update.config) != 0) {
		return false;
	}

	if (update.config_changed) {
		screen_power_note_activity();
	}

	if (update.layout_changed &&
	    screen_config_pages_set(update.page_order, APP_SCREEN_PAGE_COUNT,
				    update.page_disabled,
				    update.page_disabled_count) != 0) {
		return false;
	}

	if (update.has_page) {
		screen_app_set_page(update.page);
	} else if (update.layout_changed) {
		screen_app_refresh_layout();
	}

	if (update.has_language) {
		uint8_t previous = screen_config_language_get();

		if (screen_config_language_set(update.language) != 0) {
			return false;
		}
		if (previous != update.language) {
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
