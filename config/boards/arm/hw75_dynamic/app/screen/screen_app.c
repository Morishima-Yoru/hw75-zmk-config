/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_app.h>
#include <app/screen_config.h>
#include <app/screen_power.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/hid_usage.h>
#include <dt-bindings/zmk/hid_usage_pages.h>

#include "knob_status.h"
#include "layer_status.h"
#include "pet_status.h"
#include <app/vu_meter.h>

#define DISPLAY_NODE DT_CHOSEN(zephyr_display)
#define SCREEN_W DT_PROP(DISPLAY_NODE, width)
#define SCREEN_H DT_PROP(DISPLAY_NODE, height)

static lv_obj_t *page_funcs;
static lv_obj_t *page_vu;
static lv_obj_t *page_pet;
static lv_obj_t *pages[APP_SCREEN_PAGE_COUNT];

static bool screen_ready;
static uint8_t applied_page = APP_SCREEN_PAGE_COUNT;

static void page_apply_work_cb(struct k_work *work);

K_WORK_DEFINE(page_apply_work, page_apply_work_cb);

static void language_refresh_work_cb(struct k_work *work)
{
	ARG_UNUSED(work);

	if (!screen_ready) {
		return;
	}

	knob_status_refresh_language();
}

K_WORK_DEFINE(language_refresh_work, language_refresh_work_cb);

static lv_obj_t *create_page(lv_obj_t *parent)
{
	lv_obj_t *page = lv_obj_create(parent);

	lv_obj_set_size(page, SCREEN_W, SCREEN_H);
	lv_obj_set_pos(page, 0, 0);
	lv_obj_set_style_pad_all(page, 0, LV_PART_MAIN);
	lv_obj_set_style_border_width(page, 0, LV_PART_MAIN);
	lv_obj_set_style_radius(page, 0, LV_PART_MAIN);
	lv_obj_set_style_bg_opa(page, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_bg_color(page, lv_color_white(), LV_PART_MAIN);
	lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_add_flag(page, LV_OBJ_FLAG_HIDDEN);

	return page;
}

static uint8_t resolve_enabled_page(uint8_t page)
{
	if (page < APP_SCREEN_PAGE_COUNT && screen_config_page_is_enabled(page)) {
		return page;
	}

	uint8_t order[APP_SCREEN_PAGE_COUNT];

	screen_config_page_order_get(order);
	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		if (screen_config_page_is_enabled(order[i])) {
			return order[i];
		}
	}

	return APP_SCREEN_PAGE_FUNCTIONS;
}

static void screen_app_apply_page(uint8_t page)
{
	page = resolve_enabled_page(page);

	if (applied_page == page) {
		return;
	}

	if (applied_page == APP_SCREEN_PAGE_VU) {
		vu_meter_page_leave();
	} else if (applied_page == APP_SCREEN_PAGE_PET) {
		pet_status_page_leave();
	}

	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		if (i == page) {
			lv_obj_clear_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
		} else {
			lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
		}
	}

	applied_page = page;

	if (page == APP_SCREEN_PAGE_VU) {
		vu_meter_page_enter();
	} else if (page == APP_SCREEN_PAGE_PET) {
		pet_status_page_enter();
	}
}

static void page_apply_work_cb(struct k_work *work)
{
	ARG_UNUSED(work);

	if (!screen_ready) {
		return;
	}

	screen_app_apply_page(screen_config_page_get());
}

void screen_app_init(lv_obj_t *parent, lv_group_t *group)
{
	page_funcs = pages[APP_SCREEN_PAGE_FUNCTIONS] = create_page(parent);
	page_vu = pages[APP_SCREEN_PAGE_VU] = create_page(parent);
	page_pet = pages[APP_SCREEN_PAGE_PET] = create_page(parent);

	layer_status_init(page_funcs, group);
	vu_meter_init(page_vu);
	pet_status_init(page_pet);

	screen_ready = true;
	applied_page = APP_SCREEN_PAGE_COUNT;
	screen_app_apply_page(screen_config_page_get());
	screen_power_init();
}

void screen_app_set_page(uint8_t page)
{
	if (page >= APP_SCREEN_PAGE_COUNT || !screen_config_page_is_enabled(page)) {
		return;
	}

	screen_config_page_set(page);
	screen_power_note_activity();

	if (!screen_ready || !zmk_display_is_initialized()) {
		return;
	}

	k_work_submit_to_queue(zmk_display_work_q(), &page_apply_work);
}

uint8_t screen_app_get_page(void)
{
	return screen_config_page_get();
}

void screen_app_refresh_language(void)
{
	screen_power_note_activity();

	if (!screen_ready || !zmk_display_is_initialized()) {
		return;
	}

	k_work_submit_to_queue(zmk_display_work_q(), &language_refresh_work);
}

void screen_app_refresh_layout(void)
{
	screen_power_note_activity();

	if (!screen_ready || !zmk_display_is_initialized()) {
		return;
	}

	k_work_submit_to_queue(zmk_display_work_q(), &page_apply_work);
}

bool screen_app_handle_short_press(uint32_t key)
{
	if (key != LV_KEY_PREV && key != LV_KEY_NEXT) {
		return true;
	}

	uint8_t page = screen_config_page_get();

	if (page == APP_SCREEN_PAGE_VU) {
		vu_meter_request_clear_peak();
		return false;
	}
	if (page == APP_SCREEN_PAGE_PET) {
		pet_status_request_pet();
		return false;
	}

	return true;
}

void screen_app_handle_long_press(uint32_t key)
{
	if (key != LV_KEY_NEXT && key != LV_KEY_PREV) {
		return;
	}

	uint8_t order[APP_SCREEN_PAGE_COUNT];
	screen_config_page_order_get(order);

	uint8_t current = screen_config_page_get();
	int16_t current_pos = -1;
	int16_t first_enabled_pos = -1;
	uint8_t enabled_count = 0;

	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		if (!screen_config_page_is_enabled(order[i])) {
			continue;
		}
		if (first_enabled_pos < 0) {
			first_enabled_pos = (int16_t)i;
		}
		if (order[i] == current) {
			current_pos = (int16_t)i;
		}
		enabled_count++;
	}

	if (enabled_count == 0 || first_enabled_pos < 0) {
		return;
	}

	if (current_pos < 0) {
		screen_app_set_page(order[first_enabled_pos]);
		return;
	}

	if (enabled_count == 1) {
		screen_power_note_activity();
		return;
	}

	int8_t step = key == LV_KEY_NEXT ? 1 : -1;
	for (uint8_t offset = 1; offset <= APP_SCREEN_PAGE_COUNT; offset++) {
		int16_t index = (int16_t)((current_pos + step * offset +
					   APP_SCREEN_PAGE_COUNT * 2) %
					  APP_SCREEN_PAGE_COUNT);
		uint8_t candidate = order[index];

		if (screen_config_page_is_enabled(candidate)) {
			screen_app_set_page(candidate);
			return;
		}
	}
}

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

static int screen_key_event_listener(const zmk_event_t *eh)
{
	const struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);

	if (ev == NULL || !is_counted_key(ev)) {
		return ZMK_EV_EVENT_BUBBLE;
	}

	screen_app_handle_key_typed(1);

	return ZMK_EV_EVENT_BUBBLE;
}

void screen_app_handle_key_typed(uint32_t count)
{
	if (count == 0) {
		return;
	}

	screen_power_note_activity();

	uint8_t page = screen_config_page_get();

	if (page == APP_SCREEN_PAGE_VU) {
		vu_meter_count_keys(count);
	} else if (page == APP_SCREEN_PAGE_PET) {
		pet_status_count_keys(count);
	}
}

ZMK_LISTENER(screen_key_counter, screen_key_event_listener);
ZMK_SUBSCRIPTION(screen_key_counter, zmk_keycode_state_changed);
