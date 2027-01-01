/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <errno.h>
#include <string.h>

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
#include <app/events/knob_layout_changed.h>
#include <app/events/knob_state_changed.h>
#include <app/knob_layout.h>
#include <app/knob_text.h>
#include <app/qmk_keycode.h>

#include "knob_app.h"

#define KNOB_NODE DT_ALIAS(knob)
#define MOTOR_NODE DT_PHANDLE(KNOB_NODE, motor)

#define KNOB_APP_THREAD_STACK_SIZE 1024
#define KNOB_APP_THREAD_PRIORITY 10
#define KNOB_SETTINGS_SAVE_DEBOUNCE_MS 300

#define KEYMAP_NODE DT_INST(0, zmk_keymap)
#define KEYMAP_LAYER_CHILD_LEN(node) 1 +
#define KEYMAP_LAYERS_NUM (DT_FOREACH_CHILD(KEYMAP_NODE, KEYMAP_LAYER_CHILD_LEN) 0)

#define LAYER_LABEL(node) DT_PROP_OR(node, label, "Keybind")
#define LAYER_LABEL_INIT(node) LAYER_LABEL(node),

#define LAYER_PROFILE(node) DT_PROP_OR(node, profile, DT_NODELABEL(profile_encoder))

#define LAYER_ICON_CODEPOINT(node)                                                                 \
	(((((uint32_t)DT_PROP_BY_IDX(node, icon, 0)) & 0x0FU) << 12) |                             \
	 ((((uint32_t)DT_PROP_BY_IDX(node, icon, 1)) & 0x3FU) << 6) |                              \
	 (((uint32_t)DT_PROP_BY_IDX(node, icon, 2)) & 0x3FU))

#define LAYER_ICON(node)                                                                           \
	(KNOB_TEXT_ICON_VALID(LAYER_ICON_CODEPOINT(node)) ? LAYER_ICON_CODEPOINT(node)           \
							  : KNOB_TEXT_ICON_DEFAULT)

#define LAYER_PREF(node)                                                                           \
	{                                                                                          \
		.active = false,                                                                   \
		.name = DT_NODE_FULL_NAME(node),                                                   \
		.mode = DT_REG_ADDR(LAYER_PROFILE(node)),                                          \
		.ppr = DT_PROP(node, ppr),                                                         \
		.torque_limit = (float)DT_PROP(LAYER_PROFILE(node), torque_limit_mv) / 1000.0f,    \
		.key_up = 0,                                                                       \
		.key_down = 0,                                                                     \
		.label = LAYER_LABEL(node),                                                        \
		.icon = LAYER_ICON(node),                                                          \
	},

static const char *layer_names[KEYMAP_LAYERS_NUM] = {
	DT_FOREACH_CHILD(KEYMAP_NODE, LAYER_LABEL_INIT)
};

static const struct knob_pref layer_prefs[KEYMAP_LAYERS_NUM] = { DT_FOREACH_CHILD(KEYMAP_NODE,
										  LAYER_PREF) };

#define LAYER_ORDER_INIT(node) DT_NODE_CHILD_IDX(node),
#define LAYER_DISABLED_INIT(node) ((DT_NODE_CHILD_IDX(node) == 0) ? 0 : 1),

#define KNOB_LEGACY_LAYERS (KEYMAP_LAYERS_NUM - 1)

struct knob_layout {
	uint8_t version;
	uint8_t order[KEYMAP_LAYERS_NUM];
	uint8_t disabled[KEYMAP_LAYERS_NUM];
};

#define KNOB_SETTINGS_READ_MAX (sizeof(struct knob_pref) * KEYMAP_LAYERS_NUM)

BUILD_ASSERT((uint32_t)KNOB_SWITCH == KNOB_SETTINGS_MODE_MAX, "knob mode range changed");
BUILD_ASSERT(sizeof(struct knob_pref) == KNOB_SETTINGS_PREF_SIZE,
	     "knob pref layout changed");
BUILD_ASSERT(KNOB_SETTINGS_READ_MAX >= sizeof(struct knob_settings_pref_v2) * KEYMAP_LAYERS_NUM,
	     "knob settings buffer too small for v2 prefs");
BUILD_ASSERT(KNOB_SETTINGS_READ_MAX >= sizeof(struct knob_settings_pref_v1) * KNOB_LEGACY_LAYERS,
	     "knob settings buffer too small for v1 prefs");
BUILD_ASSERT(KNOB_SETTINGS_READ_MAX >= 1U + 2U * KEYMAP_LAYERS_NUM,
	     "knob settings buffer too small for layout");

static struct knob_layout current_layout = {
	.version = KNOB_LAYOUT_VERSION,
	.order = { DT_FOREACH_CHILD(KEYMAP_NODE, LAYER_ORDER_INIT) },
	.disabled = { DT_FOREACH_CHILD(KEYMAP_NODE, LAYER_DISABLED_INIT) },
};

static const struct device *knob = DEVICE_DT_GET(KNOB_NODE);
static const struct device *motor = DEVICE_DT_GET(MOTOR_NODE);

static bool motor_demo = false;

static struct knob_pref knob_prefs[KEYMAP_LAYERS_NUM];

static bool knob_app_mouse_enabled(void)
{
#if defined(CONFIG_HW75_HID_MOUSE)
	return true;
#else
	return false;
#endif
}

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

#ifdef CONFIG_SETTINGS
static int knob_app_settings_load_cb(const char *name, size_t len, settings_read_cb read_cb,
				     void *cb_arg, void *param)
{
	const char *next;
	uint8_t raw[KNOB_SETTINGS_READ_MAX];
	int ret;

	if (settings_name_steq(name, "layout", &next) && !next) {
		if (len > sizeof(raw)) {
			LOG_ERR("Invalid knob layout size: %d", len);
			return 0;
		}

		ret = read_cb(cb_arg, raw, len);
		if (ret < 0 || (size_t)ret != len) {
			LOG_ERR("Failed to read knob layout: %d", ret);
			return 0;
		}

		uint8_t order[KEYMAP_LAYERS_NUM];
		uint8_t disabled[KEYMAP_LAYERS_NUM];
		uint8_t keep = 0;
		enum knob_settings_layout_result res =
			knob_settings_layout_decode(raw, len, order, disabled,
						    KEYMAP_LAYERS_NUM, KNOB_LEGACY_LAYERS,
						    &keep);

		if (res == KNOB_SETTINGS_LAYOUT_INVALID_SIZE) {
			LOG_ERR("Invalid knob layout size: %d", len);
			return 0;
		}
		if (res == KNOB_SETTINGS_LAYOUT_INVALID_DATA) {
			LOG_ERR("Invalid knob layout");
			return 0;
		}

		memcpy(current_layout.order, order, KEYMAP_LAYERS_NUM);
		memcpy(current_layout.disabled, disabled, KEYMAP_LAYERS_NUM);
		current_layout.version = KNOB_LAYOUT_VERSION;

		if (res == KNOB_SETTINGS_LAYOUT_CURRENT) {
			LOG_DBG("Loaded knob layout");
		} else {
			LOG_DBG("Migrated knob layout, enabled layer %u", keep);
			if (res == KNOB_SETTINGS_LAYOUT_MIGRATED_V1) {
				LOG_DBG("Migrated legacy knob layout");
			} else {
				LOG_DBG("Migrated v2 knob layout");
			}
		}
		return 0;
	}

	if (settings_name_steq(name, "prefs", &next) && !next) {
		if (len > sizeof(raw)) {
			LOG_ERR("Invalid knob prefs size: %d", len);
			return 0;
		}

		ret = read_cb(cb_arg, raw, len);
		if (ret < 0 || (size_t)ret != len) {
			LOG_ERR("Failed to read knob prefs: %d", ret);
			return 0;
		}

		enum knob_settings_prefs_result res = knob_settings_prefs_decode(
			raw, len, knob_prefs, KEYMAP_LAYERS_NUM, KNOB_LEGACY_LAYERS,
			knob_app_mouse_enabled());

		if (res == KNOB_SETTINGS_PREFS_MIGRATED_V1) {
			LOG_DBG("Migrated knob prefs v1");
		} else if (res == KNOB_SETTINGS_PREFS_MIGRATED_V2) {
			LOG_DBG("Migrated knob prefs v2");
		} else if (res == KNOB_SETTINGS_PREFS_CURRENT) {
			LOG_DBG("Loaded knob prefs");
		} else {
			LOG_ERR("Invalid knob prefs size: %d", len);
		}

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
	ARG_UNUSED(layer_id);
	return KNOB_FUNCTION_KEYBIND;
}

bool knob_app_label_valid(const char *label)
{
	return knob_text_label_valid(label);
}

bool knob_app_icon_valid(uint32_t icon)
{
	return knob_text_icon_valid(icon);
}

uint32_t knob_app_qmk_keycode_to_zmk(uint32_t code)
{
	return qmk_keycode_to_zmk(code);
}

bool knob_app_keycode_valid(uint32_t code)
{
	return knob_settings_keycode_valid(code, knob_app_mouse_enabled());
}

uint32_t knob_app_get_keybind_raw_key(bool clockwise)
{
	uint8_t layer_id = zmk_keymap_highest_layer_active();

	if (layer_id >= KEYMAP_LAYERS_NUM) {
		return 0;
	}

	const struct knob_pref *pref = &knob_prefs[layer_id];
	return clockwise ? pref->key_up : pref->key_down;
}

uint32_t knob_app_get_keybind_key(bool clockwise)
{
	return qmk_keycode_to_zmk(knob_app_get_keybind_raw_key(clockwise));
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

	int candidate = knob_layout_first_enabled(current_layout.order, current_layout.disabled,
						  KEYMAP_LAYERS_NUM);

	if (candidate >= 0 && candidate != active) {
		zmk_keymap_layer_to((uint8_t)candidate);
	}
}

int knob_app_set_layout(const uint8_t *order, uint8_t order_count, const uint8_t *disabled,
			uint8_t disabled_count)
{
	struct knob_layout next = current_layout;
	int ret = knob_layout_set(next.disabled, order, order_count, disabled, disabled_count,
				  KEYMAP_LAYERS_NUM);

	if (ret != 0) {
		return ret;
	}

	memcpy(next.order, order, KEYMAP_LAYERS_NUM);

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
	enum knob_mode mode = (enum knob_mode)pref->mode;

	if (knob_get_mode(knob) != mode) {
		knob_set_mode(knob, mode);
	}
	knob_set_encoder_ppr(knob, pref->ppr);
	motor_set_torque_limit(motor, pref->torque_limit);

	knob_app_enable_report_delayed();

	LOG_DBG("Applied knob prefs for layer %d, pref active: %d", layer_id, pref->active);
}

void knob_app_set_pref(uint8_t layer_id, struct knob_pref *pref)
{
	if (layer_id >= KEYMAP_LAYERS_NUM || pref == NULL) {
		return;
	}

	struct knob_pref next = *pref;
	memcpy(next.name, knob_prefs[layer_id].name, KNOB_PREF_NAME_LEN);
	if (!knob_app_label_valid(next.label)) {
		knob_text_copy_label(next.label, knob_prefs[layer_id].label);
	}
	if (!knob_app_icon_valid(next.icon)) {
		next.icon = knob_prefs[layer_id].icon;
	}

	bool changed = strncmp(knob_prefs[layer_id].label, next.label, KNOB_PREF_LABEL_LEN) != 0 ||
		       knob_prefs[layer_id].icon != next.icon;

	memcpy(&knob_prefs[layer_id], &next, sizeof(struct knob_pref));
	knob_app_save_prefs();

	if (changed) {
		ZMK_EVENT_RAISE(new_app_knob_layout_changed(
			(struct app_knob_layout_changed){ .version = KNOB_LAYOUT_VERSION }));
	}

	if (layer_id == zmk_keymap_highest_layer_active()) {
		knob_app_apply_pref(layer_id);
	}
}

void knob_app_reset_pref(uint8_t layer_id)
{
	if (layer_id >= KEYMAP_LAYERS_NUM) {
		return;
	}

	const struct knob_pref *def = &layer_prefs[layer_id];
	bool changed = strncmp(knob_prefs[layer_id].label, def->label, KNOB_PREF_LABEL_LEN) != 0 ||
		       knob_prefs[layer_id].icon != def->icon;

	memcpy(&knob_prefs[layer_id], def, sizeof(struct knob_pref));
	knob_app_save_prefs();

	if (changed) {
		ZMK_EVENT_RAISE(new_app_knob_layout_changed(
			(struct app_knob_layout_changed){ .version = KNOB_LAYOUT_VERSION }));
	}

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
