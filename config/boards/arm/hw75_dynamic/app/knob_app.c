/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/settings/settings.h>
#include <zephyr/sys/util.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <knob/drivers/knob.h>
#include <knob/drivers/motor.h>

#include <zmk/activity.h>
#include <zmk/keymap.h>
#include <zmk/event_manager.h>
#include <zmk/events/activity_state_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <dt-bindings/zmk/hid_usage.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include <dt-bindings/zmk/modifiers.h>
#include <app/events/knob_layout_changed.h>
#include <app/events/knob_state_changed.h>

#include "knob_app.h"

#define KNOB_NODE DT_ALIAS(knob)
#define MOTOR_NODE DT_PHANDLE(KNOB_NODE, motor)

#define KNOB_APP_THREAD_STACK_SIZE 1024
#define KNOB_APP_THREAD_PRIORITY 10
#define KNOB_SETTINGS_SAVE_DEBOUNCE_MS 300

#define KEYMAP_NODE DT_INST(0, zmk_keymap)
#define KEYMAP_LAYER_CHILD_LEN(node) 1 +
#define KEYMAP_LAYERS_NUM (DT_FOREACH_CHILD(KEYMAP_NODE, KEYMAP_LAYER_CHILD_LEN) 0)

#define LAYER_LABEL(node)                                                                          \
	COND_CODE_0(DT_NODE_HAS_PROP(node, label), (NULL), (DT_PROP(node, label))),

#define LAYER_PROFILE(node) DT_PROP_OR(node, profile, DT_NODELABEL(profile_encoder))

#define LAYER_KIND(node)                                                                           \
	COND_CODE_1(DT_PROP(node, keybind), (KNOB_FUNCTION_KEYBIND), (KNOB_FUNCTION_LAYER)),

#define LAYER_PREF(node)                                                                           \
	{                                                                                          \
		.active = false,                                                                   \
		.name = DT_NODE_FULL_NAME(node),                                                   \
		.mode = DT_REG_ADDR(LAYER_PROFILE(node)),                                          \
		.ppr = DT_PROP(node, ppr),                                                         \
		.torque_limit = (float)DT_PROP(LAYER_PROFILE(node), torque_limit_mv) / 1000.0f,    \
		.key_up = 0,                                                                       \
		.key_down = 0,                                                                     \
	},

static const char *layer_names[KEYMAP_LAYERS_NUM] = { DT_FOREACH_CHILD(KEYMAP_NODE, LAYER_LABEL) };

static const struct knob_pref layer_prefs[KEYMAP_LAYERS_NUM] = { DT_FOREACH_CHILD(KEYMAP_NODE,
										  LAYER_PREF) };

static const enum knob_function_kind function_kinds[KEYMAP_LAYERS_NUM] = {
	DT_FOREACH_CHILD(KEYMAP_NODE, LAYER_KIND)
};

#define LAYER_ORDER_INIT(node) DT_NODE_CHILD_IDX(node),
#define LAYER_DISABLED_INIT(node)                                                                  \
	COND_CODE_1(DT_PROP(node, keybind), (1), (0)),

#define KNOB_LAYOUT_VERSION 2
#define KNOB_LAYOUT_VERSION_LEGACY 1
#define KNOB_LEGACY_LAYERS (KEYMAP_LAYERS_NUM - 1)

struct knob_layout {
	uint8_t version;
	uint8_t order[KEYMAP_LAYERS_NUM];
	uint8_t disabled[KEYMAP_LAYERS_NUM];
};

struct knob_layout_v1 {
	uint8_t version;
	uint8_t order[KNOB_LEGACY_LAYERS];
	uint8_t disabled[KNOB_LEGACY_LAYERS];
};

struct knob_pref_v1 {
	bool active;
	char name[KNOB_PREF_NAME_LEN];
	enum knob_mode mode;
	int ppr;
	float torque_limit;
};

static struct knob_layout current_layout = {
	.version = KNOB_LAYOUT_VERSION,
	.order = { DT_FOREACH_CHILD(KEYMAP_NODE, LAYER_ORDER_INIT) },
	.disabled = { DT_FOREACH_CHILD(KEYMAP_NODE, LAYER_DISABLED_INIT) },
};

static const struct device *knob = DEVICE_DT_GET(KNOB_NODE);
static const struct device *motor = DEVICE_DT_GET(MOTOR_NODE);

static bool motor_demo = false;

static struct knob_pref knob_prefs[KEYMAP_LAYERS_NUM];

static struct k_work_delayable knob_enable_report_work;

static void knob_app_enable_report_delayed_work(struct k_work *work)
{
	ARG_UNUSED(work);
	knob_set_encoder_report(knob, true);
}

static void knob_app_enable_report_delayed(void)
{
	k_work_reschedule(&knob_enable_report_work, K_MSEC(500));
}

static void knob_app_disable_report(void)
{
	struct k_work_sync sync;
	k_work_cancel_delayable_sync(&knob_enable_report_work, &sync);
	knob_set_encoder_report(knob, false);
}

K_THREAD_STACK_DEFINE(knob_work_stack_area, KNOB_APP_THREAD_STACK_SIZE);
static struct k_work_q knob_work_q;

ZMK_EVENT_IMPL(app_knob_state_changed);
ZMK_EVENT_IMPL(app_knob_layout_changed);

static void knob_app_apply_pref(uint8_t layer_id);

static void knob_app_calibrate(struct k_work *work)
{
	ZMK_EVENT_RAISE(new_app_knob_state_changed((struct app_knob_state_changed){
		.enable = false,
		.demo = false,
		.calibration = KNOB_CALIBRATING,
	}));

	int ret = motor_calibrate_auto(motor);
	if (ret == 0) {
		knob_app_apply_pref(zmk_keymap_highest_layer_active());

		ZMK_EVENT_RAISE(new_app_knob_state_changed((struct app_knob_state_changed){
			.enable = true,
			.demo = false,
			.calibration = KNOB_CALIBRATE_OK,
		}));
	} else {
		LOG_ERR("Motor is not calibrated");

		ZMK_EVENT_RAISE(new_app_knob_state_changed((struct app_knob_state_changed){
			.enable = false,
			.demo = false,
			.calibration = KNOB_CALIBRATE_FAILED,
		}));
	}
}

K_WORK_DEFINE(calibrate_work, knob_app_calibrate);

bool knob_app_get_demo(void)
{
	return motor_demo;
}

void knob_app_set_demo(bool demo)
{
	if (!knob || !motor) {
		return;
	}

	if (!motor_is_calibrated(motor)) {
		return;
	}

	motor_demo = demo;
	if (demo) {
		knob_app_disable_report();
	} else {
		knob_app_apply_pref(zmk_keymap_highest_layer_active());
	}

	ZMK_EVENT_RAISE(new_app_knob_state_changed((struct app_knob_state_changed){
		.enable = true,
		.demo = demo,
		.calibration = KNOB_CALIBRATE_OK,
	}));
}

static bool knob_layout_valid(const struct knob_layout *layout)
{
	uint32_t seen = 0;

	if (layout->version != KNOB_LAYOUT_VERSION) {
		return false;
	}

	for (uint8_t i = 0; i < KEYMAP_LAYERS_NUM; i++) {
		uint8_t layer = layout->order[i];

		if (layer >= KEYMAP_LAYERS_NUM || (seen & BIT(layer)) != 0 ||
		    layout->disabled[i] > 1) {
			return false;
		}
		seen |= BIT(layer);
	}

	return true;
}

static bool knob_layout_v1_valid(const struct knob_layout_v1 *layout)
{
	uint32_t seen = 0;

	if (layout->version != KNOB_LAYOUT_VERSION_LEGACY) {
		return false;
	}

	for (uint8_t i = 0; i < KNOB_LEGACY_LAYERS; i++) {
		uint8_t layer = layout->order[i];

		if (layer >= KNOB_LEGACY_LAYERS || (seen & BIT(layer)) != 0 ||
		    layout->disabled[i] > 1) {
			return false;
		}
		seen |= BIT(layer);
	}

	return true;
}

#ifdef CONFIG_SETTINGS
static void knob_app_load_prefs(const struct knob_pref *loader, size_t count)
{
	for (size_t i = 0; i < count; i++) {
		LOG_DBG("Read knob pref %d: layer=\"%s\", active=%d", i, loader[i].name,
			loader[i].active);

		if (!loader[i].active) {
			continue;
		}

		for (uint8_t j = 0; j < ARRAY_SIZE(knob_prefs); j++) {
			/* Names may fill the whole fixed buffer without a trailing NUL. */
			if (strncmp(loader[i].name, knob_prefs[j].name, KNOB_PREF_NAME_LEN) ==
			    0) {
				memcpy(&knob_prefs[j], &loader[i], sizeof(struct knob_pref));

				LOG_DBG("Loaded knob pref %d for layer %d \"%s\": mode=%d, ppr=%d, torque_limit=%.03f",
					i, j, knob_prefs[j].name, knob_prefs[j].mode,
					knob_prefs[j].ppr, knob_prefs[j].torque_limit);

				break;
			}
		}
	}
}

static void knob_app_load_prefs_v1(const struct knob_pref_v1 *loader, size_t count)
{
	for (size_t i = 0; i < count; i++) {
		if (!loader[i].active) {
			continue;
		}

		for (uint8_t j = 0; j < ARRAY_SIZE(knob_prefs); j++) {
			if (strncmp(loader[i].name, knob_prefs[j].name, KNOB_PREF_NAME_LEN) ==
			    0) {
				knob_prefs[j].active = loader[i].active;
				knob_prefs[j].mode = loader[i].mode;
				knob_prefs[j].ppr = loader[i].ppr;
				knob_prefs[j].torque_limit = loader[i].torque_limit;

				LOG_DBG("Migrated knob pref %d for layer %d \"%s\"", i, j,
					knob_prefs[j].name);

				break;
			}
		}
	}
}

static int knob_app_settings_load_cb(const char *name, size_t len, settings_read_cb read_cb,
				     void *cb_arg, void *param)
{
	const char *next;
	struct knob_pref loader[KEYMAP_LAYERS_NUM];
	struct knob_pref_v1 loader_v1[KNOB_LEGACY_LAYERS];
	struct knob_layout layout_loader;
	struct knob_layout_v1 layout_loader_v1;
	int ret;

	if (settings_name_steq(name, "layout", &next) && !next) {
		if (len == sizeof(layout_loader_v1)) {
			ret = read_cb(cb_arg, &layout_loader_v1, sizeof(layout_loader_v1));
			if (ret < 0) {
				LOG_ERR("Failed to read knob layout: %d", ret);
				return 0;
			}
			if (!knob_layout_v1_valid(&layout_loader_v1)) {
				LOG_ERR("Invalid legacy knob layout");
				return 0;
			}

			struct knob_layout migrated = current_layout;
			migrated.version = KNOB_LAYOUT_VERSION;
			for (uint8_t i = 0; i < KNOB_LEGACY_LAYERS; i++) {
				migrated.order[i] = layout_loader_v1.order[i];
				migrated.disabled[i] = layout_loader_v1.disabled[i];
			}
			current_layout = migrated;
			LOG_DBG("Migrated knob layout");
			return 0;
		}

		if (len != sizeof(layout_loader)) {
			LOG_ERR("Invalid knob layout size: %d", len);
			return 0;
		}

		ret = read_cb(cb_arg, &layout_loader, sizeof(layout_loader));
		if (ret < 0) {
			LOG_ERR("Failed to read knob layout: %d", ret);
			return 0;
		}

		if (!knob_layout_valid(&layout_loader)) {
			LOG_ERR("Invalid knob layout");
			return 0;
		}

		current_layout = layout_loader;
		LOG_DBG("Loaded knob layout");

		return 0;
	}

	if (settings_name_steq(name, "prefs", &next) && !next) {
		if (len == sizeof(loader_v1)) {
			ret = read_cb(cb_arg, &loader_v1, sizeof(loader_v1));
			if (ret < 0) {
				LOG_ERR("Failed to read knob prefs: %d", ret);
				return 0;
			}

			knob_app_load_prefs_v1(loader_v1, ARRAY_SIZE(loader_v1));
			LOG_DBG("Migrated knob prefs");
			return 0;
		}

		if (len != sizeof(loader)) {
			LOG_ERR("Invalid knob prefs size: %d", len);
			return 0;
		}

		ret = read_cb(cb_arg, &loader, sizeof(loader));
		if (ret < 0) {
			LOG_ERR("Failed to read knob prefs: %d", ret);
			return 0;
		}

		knob_app_load_prefs(loader, ARRAY_SIZE(loader));
		LOG_DBG("Loaded knob prefs");

		return 0;
	}

	return 0;
}

static void knob_app_save_prefs_work(struct k_work *work)
{
	ARG_UNUSED(work);
	int ret = settings_save_one("app/knob/prefs", &knob_prefs, sizeof(knob_prefs));
	if (ret != 0) {
		LOG_ERR("Failed saving prefs: %d", ret);
	} else {
		LOG_DBG("Saved knob prefs");
	}
}

static void knob_app_save_layout_work(struct k_work *work)
{
	ARG_UNUSED(work);
	int ret = settings_save_one("app/knob/layout", &current_layout, sizeof(current_layout));
	if (ret != 0) {
		LOG_ERR("Failed saving layout: %d", ret);
	} else {
		LOG_DBG("Saved knob layout");
	}
}

static struct k_work_delayable knob_app_save_work;
static struct k_work_delayable knob_app_save_layout_work_item;
#endif

int knob_app_save_prefs(void)
{
#ifdef CONFIG_SETTINGS
	int ret = k_work_reschedule(&knob_app_save_work, K_MSEC(KNOB_SETTINGS_SAVE_DEBOUNCE_MS));
	return MIN(ret, 0);
#else
	return 0;
#endif
}

static int knob_app_save_layout(void)
{
#ifdef CONFIG_SETTINGS
	int ret = k_work_reschedule(&knob_app_save_layout_work_item,
				    K_MSEC(KNOB_SETTINGS_SAVE_DEBOUNCE_MS));
	return MIN(ret, 0);
#else
	return 0;
#endif
}

uint8_t knob_app_layer_count(void)
{
	return KEYMAP_LAYERS_NUM;
}

enum knob_function_kind knob_app_get_function_kind(uint8_t layer_id)
{
	if (layer_id >= KEYMAP_LAYERS_NUM) {
		return KNOB_FUNCTION_LAYER;
	}
	return function_kinds[layer_id];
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

static uint32_t qmk_keycode_to_zmk(uint32_t code)
{
	if (code == 0 || code > 0x1FFF) {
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

uint32_t knob_app_get_keybind_key(bool clockwise)
{
	for (uint8_t i = 0; i < KEYMAP_LAYERS_NUM; i++) {
		if (function_kinds[i] != KNOB_FUNCTION_KEYBIND) {
			continue;
		}
		const struct knob_pref *pref = &knob_prefs[i];
		return qmk_keycode_to_zmk(clockwise ? pref->key_up : pref->key_down);
	}
	return 0;
}

bool knob_app_is_layer_disabled(uint8_t layer_id)
{
	return layer_id < KEYMAP_LAYERS_NUM && current_layout.disabled[layer_id] != 0;
}

const uint8_t *knob_app_get_layer_order(void)
{
	return current_layout.order;
}

static void knob_app_activate_first_enabled(void)
{
	uint8_t active = zmk_keymap_highest_layer_active();

	if (active < KEYMAP_LAYERS_NUM && !current_layout.disabled[active]) {
		return;
	}

	for (uint8_t i = 0; i < KEYMAP_LAYERS_NUM; i++) {
		uint8_t candidate = current_layout.order[i];

		if (!current_layout.disabled[candidate]) {
			if (candidate != active) {
				zmk_keymap_layer_to(candidate);
			}
			return;
		}
	}
}

int knob_app_set_layout(const uint8_t *order, uint8_t order_count, const uint8_t *disabled,
			uint8_t disabled_count)
{
	struct knob_layout next = current_layout;
	uint32_t seen = 0;

	if (order == NULL || order_count != KEYMAP_LAYERS_NUM ||
	    (disabled_count > 0 && disabled == NULL)) {
		return -EINVAL;
	}

	for (uint8_t i = 0; i < order_count; i++) {
		uint8_t layer = order[i];

		if (layer >= KEYMAP_LAYERS_NUM || (seen & BIT(layer)) != 0) {
			return -EINVAL;
		}
		seen |= BIT(layer);
		next.order[i] = layer;
	}

	memset(next.disabled, 0, sizeof(next.disabled));
	for (uint8_t i = 0; i < disabled_count; i++) {
		uint8_t layer = disabled[i];

		if (layer >= KEYMAP_LAYERS_NUM) {
			return -EINVAL;
		}
		next.disabled[layer] = 1;
	}

	current_layout = next;
	knob_app_save_layout();
	knob_app_activate_first_enabled();
	knob_app_apply_pref(zmk_keymap_highest_layer_active());

	ZMK_EVENT_RAISE(new_app_knob_layout_changed(
		(struct app_knob_layout_changed){ .version = KNOB_LAYOUT_VERSION }));

	return 0;
}

int knob_app_get_prefs(const struct knob_pref **prefs, const char ***names)
{
	*prefs = &knob_prefs[0];
	if (names != NULL) {
		*names = &layer_names[0];
	}
	return KEYMAP_LAYERS_NUM;
}

const struct knob_pref *knob_app_get_pref(uint8_t layer_id)
{
	if (layer_id >= KEYMAP_LAYERS_NUM) {
		return NULL;
	}
	return &knob_prefs[layer_id];
}

static void knob_app_apply_pref(uint8_t layer_id)
{
	if (layer_id >= KEYMAP_LAYERS_NUM || motor_demo) {
		return;
	}

	knob_app_disable_report();

	if (current_layout.disabled[layer_id]) {
		if (knob_get_mode(knob) != KNOB_DISABLE) {
			knob_set_mode(knob, KNOB_DISABLE);
		}
		LOG_DBG("Layer %d is disabled", layer_id);
		return;
	}

	struct knob_pref *pref = &knob_prefs[layer_id];
	if (knob_get_mode(knob) != pref->mode) {
		knob_set_mode(knob, pref->mode);
	}
	knob_set_encoder_ppr(knob, pref->ppr);
	motor_set_torque_limit(motor, pref->torque_limit);

	knob_app_enable_report_delayed();

	LOG_DBG("Applied knob prefs for layer %d, pref active: %d", layer_id, pref->active);
}

void knob_app_set_pref(uint8_t layer_id, struct knob_pref *pref)
{
	if (layer_id >= KEYMAP_LAYERS_NUM) {
		return;
	}

	memcpy(&knob_prefs[layer_id], pref, sizeof(struct knob_pref));
	knob_app_save_prefs();

	if (layer_id == zmk_keymap_highest_layer_active()) {
		knob_app_apply_pref(layer_id);
	}
}

void knob_app_reset_pref(uint8_t layer_id)
{
	if (layer_id >= KEYMAP_LAYERS_NUM) {
		return;
	}

	memcpy(&knob_prefs[layer_id], &layer_prefs[layer_id], sizeof(struct knob_pref));
	knob_app_save_prefs();

	if (layer_id == zmk_keymap_highest_layer_active()) {
		knob_app_apply_pref(layer_id);
	}
}

static int knob_app_event_listener(const zmk_event_t *eh)
{
	if (!knob || !motor) {
		return -ENODEV;
	}

	if (!motor_is_calibrated(motor) || motor_demo) {
		return 0;
	}

	if (as_zmk_activity_state_changed(eh)) {
		bool active = zmk_activity_get_state() == ZMK_ACTIVITY_ACTIVE;

		knob_set_enable(knob, active);

		ZMK_EVENT_RAISE(new_app_knob_state_changed((struct app_knob_state_changed){
			.enable = active,
			.demo = false,
			.calibration = KNOB_CALIBRATE_OK,
		}));

		return 0;
	} else if (as_zmk_layer_state_changed(eh)) {
		knob_app_apply_pref(zmk_keymap_highest_layer_active());
		return 0;
	}

	return -ENOTSUP;
}

static int knob_app_init(const struct device *dev)
{
	ARG_UNUSED(dev);
	int ret;

	memcpy(&knob_prefs, &layer_prefs, sizeof(layer_prefs));

#ifdef CONFIG_SETTINGS
	ret = settings_subsys_init();
	if (ret) {
		LOG_ERR("Failed to initializing settings subsys: %d", ret);
	}

	ret = settings_load_subtree_direct("app/knob", knob_app_settings_load_cb, NULL);
	if (ret) {
		LOG_ERR("Failed to load knob settings: %d", ret);
	}

	k_work_init_delayable(&knob_app_save_work, knob_app_save_prefs_work);
	k_work_init_delayable(&knob_app_save_layout_work_item, knob_app_save_layout_work);
#endif

	knob_app_activate_first_enabled();

	k_work_init_delayable(&knob_enable_report_work, knob_app_enable_report_delayed_work);

	k_work_queue_start(&knob_work_q, knob_work_stack_area,
			   K_THREAD_STACK_SIZEOF(knob_work_stack_area), KNOB_APP_THREAD_PRIORITY,
			   NULL);

	k_work_submit_to_queue(&knob_work_q, &calibrate_work);

	return 0;
}

ZMK_LISTENER(knob_app, knob_app_event_listener);
ZMK_SUBSCRIPTION(knob_app, zmk_activity_state_changed);
ZMK_SUBSCRIPTION(knob_app, zmk_layer_state_changed);

SYS_INIT(knob_app_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
