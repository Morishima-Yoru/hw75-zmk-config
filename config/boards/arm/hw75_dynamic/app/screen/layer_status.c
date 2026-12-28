/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include "layer_status.h"

#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display.h>
#include <zmk/keymap.h>
#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>

#include <app/events/knob_layout_changed.h>

#ifdef CONFIG_HW75_KNOB
#include "knob_app.h"
#endif

#define DISPLAY_NODE DT_CHOSEN(zephyr_display)

#define SCREEN_W DT_PROP(DISPLAY_NODE, width)
#define SCREEN_H DT_PROP(DISPLAY_NODE, height)
#define ITEM_SIZE MIN(SCREEN_W, SCREEN_H)

#define KEYMAP_NODE DT_INST(0, zmk_keymap)

#define LAYER_CHILD_LEN(node) 1 +
#define KEYMAP_LAYERS_NUM (DT_FOREACH_CHILD(KEYMAP_NODE, LAYER_CHILD_LEN) 0)

#define DEFAULT_LAYER_ICON 0xF11C

LV_FONT_DECLARE(mono_19);
LV_FONT_DECLARE(zfull_12);

static lv_obj_t *layer_list;
static lv_group_t *layer_group;
static lv_obj_t *layer_items[KEYMAP_LAYERS_NUM] = {};

static lv_style_t st_list;
static lv_style_t st_item;
static lv_style_t st_item_focused;

struct layer_status_state {
	uint8_t index;
};

static bool layer_disabled(uint8_t layer_id)
{
#ifdef CONFIG_HW75_KNOB
	return knob_app_is_layer_disabled(layer_id);
#else
	ARG_UNUSED(layer_id);
	return false;
#endif
}

static void layer_icon_text(uint8_t layer_id, char out[5])
{
	uint32_t cp = DEFAULT_LAYER_ICON;

#ifdef CONFIG_HW75_KNOB
	const struct knob_pref *pref = knob_app_get_pref(layer_id);

	if (pref != NULL && pref->icon >= 0xF101 && pref->icon <= 0xF1B4) {
		cp = pref->icon;
	}
#else
	ARG_UNUSED(layer_id);
#endif

	if (cp < 0x80) {
		out[0] = (char)cp;
		out[1] = '\0';
	} else if (cp < 0x800) {
		out[0] = (char)(0xC0 | (cp >> 6));
		out[1] = (char)(0x80 | (cp & 0x3F));
		out[2] = '\0';
	} else if (cp < 0x10000) {
		out[0] = (char)(0xE0 | (cp >> 12));
		out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
		out[2] = (char)(0x80 | (cp & 0x3F));
		out[3] = '\0';
	} else {
		out[0] = (char)(0xF0 | (cp >> 18));
		out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
		out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
		out[3] = (char)(0x80 | (cp & 0x3F));
		out[4] = '\0';
	}
}

static void update_layer_status(struct layer_status_state *state)
{
	uint8_t index = state->index;

	if (index >= KEYMAP_LAYERS_NUM) {
		return;
	}

	if (layer_items[index] != NULL) {
		lv_group_focus_obj(layer_items[index]);
	}
}

static void layer_status_update_cb(struct layer_status_state state)
{
	update_layer_status(&state);
}

static struct layer_status_state layer_status_get_state(const zmk_event_t *eh)
{
	uint8_t index = zmk_keymap_highest_layer_active();
	return (struct layer_status_state){ .index = index };
}

ZMK_DISPLAY_WIDGET_LISTENER(layer_status_subscribtion, struct layer_status_state,
			    layer_status_update_cb, layer_status_get_state)

ZMK_SUBSCRIPTION(layer_status_subscribtion, zmk_layer_state_changed);

static void layer_button_selected(lv_event_t *event)
{
	int layer_id = (int)(intptr_t)event->user_data;
	if (layer_id != zmk_keymap_highest_layer_active()) {
		zmk_keymap_layer_to((uint8_t)layer_id);
	}
}

static void layer_status_rebuild(void)
{
	if (layer_list == NULL || layer_group == NULL) {
		return;
	}

	for (int i = 0; i < KEYMAP_LAYERS_NUM; i++) {
		if (layer_items[i] != NULL) {
			lv_group_remove_obj(layer_items[i]);
			layer_items[i] = NULL;
		}
	}
	lv_obj_clean(layer_list);

#ifdef CONFIG_HW75_KNOB
	const uint8_t *order = knob_app_get_layer_order();
#else
	const uint8_t *order = NULL;
#endif

	for (int pos = 0; pos < KEYMAP_LAYERS_NUM; pos++) {
		uint8_t i = order != NULL ? order[pos] : (uint8_t)pos;

		if (i >= KEYMAP_LAYERS_NUM || layer_disabled(i)) {
			continue;
		}

		char icon[5];
		layer_icon_text(i, icon);

		lv_obj_t *btn = layer_items[i] = lv_list_add_btn(layer_list, NULL, icon);
		lv_obj_add_style(btn, &st_item, LV_PART_MAIN);
		lv_obj_add_style(btn, &st_item_focused, LV_PART_MAIN | LV_STATE_FOCUSED);
		lv_obj_set_size(btn, ITEM_SIZE, ITEM_SIZE);
		lv_obj_add_event_cb(btn, layer_button_selected, LV_EVENT_FOCUSED,
				    (void *)(uintptr_t)i);

		lv_obj_t *label = lv_obj_get_child(btn, 0);
		lv_obj_set_flex_grow(label, 0);

		lv_group_add_obj(layer_group, btn);
	}
}

#ifdef CONFIG_HW75_KNOB
struct layer_layout_state {
	uint8_t index;
};

static void layer_layout_update_cb(struct layer_layout_state state)
{
	ARG_UNUSED(state);

	layer_status_rebuild();

	struct layer_status_state status = { .index = zmk_keymap_highest_layer_active() };
	update_layer_status(&status);
}

static struct layer_layout_state layer_layout_get_state(const zmk_event_t *eh)
{
	ARG_UNUSED(eh);
	return (struct layer_layout_state){ .index = zmk_keymap_highest_layer_active() };
}

ZMK_DISPLAY_WIDGET_LISTENER(layer_layout_subscription, struct layer_layout_state,
			    layer_layout_update_cb, layer_layout_get_state)

ZMK_SUBSCRIPTION(layer_layout_subscription, app_knob_layout_changed);
#endif

int layer_status_init(lv_obj_t *parent, lv_group_t *group)
{
	lv_style_init(&st_list);
	lv_style_set_flex_grow(&st_list, 1);

	lv_style_init(&st_item);
	lv_style_set_radius(&st_item, 3);
	lv_style_set_flex_main_place(&st_item, LV_FLEX_ALIGN_CENTER);
	lv_style_set_flex_track_place(&st_item, LV_FLEX_ALIGN_CENTER);
	lv_style_set_bg_opa(&st_item, LV_OPA_0);
	lv_style_set_bg_color(&st_item, lv_color_black());
	lv_style_set_text_color(&st_item, lv_color_black());
	lv_style_set_text_font(&st_item, &mono_19);

	lv_style_init(&st_item_focused);
	lv_style_set_bg_opa(&st_item_focused, LV_OPA_100);
	lv_style_set_text_color(&st_item_focused, lv_color_white());

	lv_obj_t *cont = lv_obj_create(parent);
	lv_obj_set_size(cont, LV_PCT(100), LV_PCT(100));
	lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);

	lv_obj_t *list = layer_list = lv_list_create(cont);
	lv_obj_add_style(list, &st_list, LV_PART_MAIN);
	layer_group = group;

#ifdef CONFIG_HW75_KNOB
	layer_layout_subscription_init();
#else
	layer_status_rebuild();
#endif
	layer_status_subscribtion_init();

	return 0;
}
