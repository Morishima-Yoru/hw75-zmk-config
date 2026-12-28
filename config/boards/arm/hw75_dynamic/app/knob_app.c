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
#include <dt-bindings/zmk/hid_usage.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include <dt-bindings/zmk/modifiers.h>
#include <app/events/knob_layout_changed.h>
#include <app/events/knob_state_changed.h>
#include <app/hid_mouse.h>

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

#define KNOB_ICON_VALID(cp) ((cp) >= KNOB_PREF_ICON_MIN && (cp) <= KNOB_PREF_ICON_MAX)

#define LAYER_ICON_CODEPOINT(node)                                                                 \
	(((((uint32_t)DT_PROP_BY_IDX(node, icon, 0)) & 0x0FU) << 12) |                             \
	 ((((uint32_t)DT_PROP_BY_IDX(node, icon, 1)) & 0x3FU) << 6) |                              \
	 (((uint32_t)DT_PROP_BY_IDX(node, icon, 2)) & 0x3FU))

#define LAYER_ICON(node)                                                                           \
	(KNOB_ICON_VALID(LAYER_ICON_CODEPOINT(node)) ? LAYER_ICON_CODEPOINT(node)                \
						     : KNOB_PREF_ICON_DEFAULT)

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

#define KNOB_LAYOUT_VERSION 3
#define KNOB_LAYOUT_VERSION_V2 2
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

struct knob_pref_v2 {
	bool active;
	char name[KNOB_PREF_NAME_LEN];
	enum knob_mode mode;
	int ppr;
	float torque_limit;
	uint32_t key_up;
	uint32_t key_down;
};

struct knob_pref_v1 {
	bool active;
	char name[KNOB_PREF_NAME_LEN];
	enum knob_mode mode;
	int ppr;
	float torque_limit;
};

BUILD_ASSERT(sizeof(struct knob_pref_v2) == 36, "legacy knob pref layout changed");
BUILD_ASSERT(sizeof(struct knob_pref_v2) * KEYMAP_LAYERS_NUM == 216,
	     "legacy knob prefs size changed");
BUILD_ASSERT(sizeof(struct knob_pref_v1) * KNOB_LEGACY_LAYERS == 140,
	     "legacy knob prefs v1 size changed");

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
static void knob_app_copy_label(char dest[KNOB_PREF_LABEL_LEN], const char *src);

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

static bool knob_layout_entries_valid(const uint8_t *order, const uint8_t *disabled, uint8_t count)
{
	uint32_t seen = 0;

	for (uint8_t i = 0; i < count; i++) {
		uint8_t layer = order[i];

		if (layer >= count || (seen & BIT(layer)) != 0 || disabled[i] > 1) {
			return false;
		}
		seen |= BIT(layer);
	}

	return true;
}

static bool knob_layout_valid(const struct knob_layout *layout)
{
	return layout->version == KNOB_LAYOUT_VERSION &&
	       knob_layout_entries_valid(layout->order, layout->disabled, KEYMAP_LAYERS_NUM);
}

static bool knob_layout_v2_valid(const struct knob_layout *layout)
{
	return layout->version == KNOB_LAYOUT_VERSION_V2 &&
	       knob_layout_entries_valid(layout->order, layout->disabled, KEYMAP_LAYERS_NUM);
}

static bool knob_layout_v1_valid(const struct knob_layout_v1 *layout)
{
	return layout->version == KNOB_LAYOUT_VERSION_LEGACY &&
	       knob_layout_entries_valid(layout->order, layout->disabled, KNOB_LEGACY_LAYERS);
}

static void knob_app_migrate_layout(const uint8_t *order, const uint8_t *disabled,
				    uint8_t old_layers)
{
	struct knob_layout migrated = {
		.version = KNOB_LAYOUT_VERSION,
	};
	uint8_t pos = 0;
	uint8_t keep = 0;
	bool found = false;

	/* The legacy keybind slot is the only pre-v3 slot that emits keys. */
	if (old_layers == KEYMAP_LAYERS_NUM && !disabled[KEYMAP_LAYERS_NUM - 1]) {
		keep = KEYMAP_LAYERS_NUM - 1;
		found = true;
	}

	for (uint8_t i = 0; i < old_layers; i++) {
		uint8_t layer = order[i];

		migrated.order[pos++] = layer;
		if (!found && !disabled[layer]) {
			keep = layer;
			found = true;
		}
	}

	for (uint8_t layer = old_layers; layer < KEYMAP_LAYERS_NUM; layer++) {
		migrated.order[pos++] = layer;
	}

	for (uint8_t layer = 0; layer < KEYMAP_LAYERS_NUM; layer++) {
		migrated.disabled[layer] = layer == keep ? 0 : 1;
	}

	current_layout = migrated;
	LOG_DBG("Migrated knob layout, enabled layer %u", keep);
}

#ifdef CONFIG_SETTINGS
static int knob_app_find_layer_by_name(const char *name)
{
	for (uint8_t i = 0; i < KEYMAP_LAYERS_NUM; i++) {
		/* Names may fill the whole fixed buffer without a trailing NUL. */
		if (strncmp(name, layer_prefs[i].name, KNOB_PREF_NAME_LEN) == 0) {
			return i;
		}
	}
	return -1;
}

static void knob_app_store_loaded_pref(uint8_t target, bool active, enum knob_mode mode, int ppr,
				       float torque_limit, uint32_t key_up, uint32_t key_down,
				       const char *label, uint32_t icon)
{
	struct knob_pref next = layer_prefs[target];

	next.active = active;
	if (mode >= KNOB_DISABLE && mode <= KNOB_SWITCH) {
		next.mode = mode;
	}
	if (ppr > 0) {
		next.ppr = ppr;
	}
	next.torque_limit = torque_limit;
	if (knob_app_keycode_valid(key_up)) {
		next.key_up = key_up;
	}
	if (knob_app_keycode_valid(key_down)) {
		next.key_down = key_down;
	}
	if (label != NULL && knob_app_label_valid(label)) {
		knob_app_copy_label(next.label, label);
	}
	if (knob_app_icon_valid(icon)) {
		next.icon = icon;
	}

	knob_prefs[target] = next;
}

static void knob_app_load_prefs(const struct knob_pref *loader, size_t count)
{
	for (size_t i = 0; i < count && i < KEYMAP_LAYERS_NUM; i++) {
		if (!loader[i].active) {
			continue;
		}

		/* New-format prefs are stored in DT child order; names can truncate. */
		knob_app_store_loaded_pref((uint8_t)i, loader[i].active, loader[i].mode,
					   loader[i].ppr, loader[i].torque_limit,
					   loader[i].key_up, loader[i].key_down, loader[i].label,
					   loader[i].icon);

		LOG_DBG("Loaded knob pref %d for layer %d \"%s\": mode=%d, ppr=%d, torque_limit=%.03f",
			i, (int)i, knob_prefs[i].label, knob_prefs[i].mode, knob_prefs[i].ppr,
			knob_prefs[i].torque_limit);
	}
}

static void knob_app_load_prefs_v2(const struct knob_pref_v2 *loader, size_t count)
{
	for (size_t i = 0; i < count && i < KEYMAP_LAYERS_NUM; i++) {
		if (!loader[i].active) {
			continue;
		}

		int target = knob_app_find_layer_by_name(loader[i].name);
		if (target < 0) {
			target = (int)i;
		}

		knob_app_store_loaded_pref((uint8_t)target, loader[i].active, loader[i].mode,
					   loader[i].ppr, loader[i].torque_limit,
					   loader[i].key_up, loader[i].key_down, NULL, 0);
		LOG_DBG("Migrated knob pref %d for layer %d \"%s\"", i, target,
			knob_prefs[target].name);
	}
}

static void knob_app_load_prefs_v1(const struct knob_pref_v1 *loader, size_t count)
{
	for (size_t i = 0; i < count && i < KEYMAP_LAYERS_NUM; i++) {
		if (!loader[i].active) {
			continue;
		}

		int target = knob_app_find_layer_by_name(loader[i].name);
		if (target < 0) {
			target = (int)i;
		}

		knob_app_store_loaded_pref((uint8_t)target, loader[i].active, loader[i].mode,
					   loader[i].ppr, loader[i].torque_limit, 0, 0, NULL, 0);
		LOG_DBG("Migrated knob pref %d for layer %d \"%s\"", i, target,
			knob_prefs[target].name);
	}
}

static int knob_app_settings_load_cb(const char *name, size_t len, settings_read_cb read_cb,
				     void *cb_arg, void *param)
{
	const char *next;
	union {
		struct knob_pref prefs[KEYMAP_LAYERS_NUM];
		struct knob_pref_v2 v2[KEYMAP_LAYERS_NUM];
		struct knob_pref_v1 v1[KNOB_LEGACY_LAYERS];
	} loader;
	struct knob_layout layout_loader;
	struct knob_layout_v1 layout_loader_v1;
	int ret;

	if (settings_name_steq(name, "layout", &next) && !next) {
		if (len == sizeof(layout_loader_v1)) {
			ret = read_cb(cb_arg, &layout_loader_v1, sizeof(layout_loader_v1));
			if (ret < 0 || (size_t)ret != sizeof(layout_loader_v1)) {
				LOG_ERR("Failed to read knob layout: %d", ret);
				return 0;
			}
			if (!knob_layout_v1_valid(&layout_loader_v1)) {
				LOG_ERR("Invalid legacy knob layout");
				return 0;
			}

			knob_app_migrate_layout(layout_loader_v1.order,
						layout_loader_v1.disabled, KNOB_LEGACY_LAYERS);
			LOG_DBG("Migrated legacy knob layout");
			return 0;
		}

		if (len != sizeof(layout_loader)) {
			LOG_ERR("Invalid knob layout size: %d", len);
			return 0;
		}

		ret = read_cb(cb_arg, &layout_loader, sizeof(layout_loader));
		if (ret < 0 || (size_t)ret != sizeof(layout_loader)) {
			LOG_ERR("Failed to read knob layout: %d", ret);
			return 0;
		}

		if (knob_layout_valid(&layout_loader)) {
			current_layout = layout_loader;
			LOG_DBG("Loaded knob layout");
			return 0;
		}

		if (knob_layout_v2_valid(&layout_loader)) {
			knob_app_migrate_layout(layout_loader.order, layout_loader.disabled,
						KEYMAP_LAYERS_NUM);
			LOG_DBG("Migrated v2 knob layout");
			return 0;
		}

		LOG_ERR("Invalid knob layout");
		return 0;
	}

	if (settings_name_steq(name, "prefs", &next) && !next) {
		if (len == sizeof(loader.v1)) {
			ret = read_cb(cb_arg, &loader.v1, sizeof(loader.v1));
			if (ret < 0 || (size_t)ret != sizeof(loader.v1)) {
				LOG_ERR("Failed to read knob prefs: %d", ret);
				return 0;
			}

			knob_app_load_prefs_v1(loader.v1, ARRAY_SIZE(loader.v1));
			LOG_DBG("Migrated knob prefs v1");
			return 0;
		}

		if (len == sizeof(loader.v2)) {
			ret = read_cb(cb_arg, &loader.v2, sizeof(loader.v2));
			if (ret < 0 || (size_t)ret != sizeof(loader.v2)) {
				LOG_ERR("Failed to read knob prefs: %d", ret);
				return 0;
			}

			knob_app_load_prefs_v2(loader.v2, ARRAY_SIZE(loader.v2));
			LOG_DBG("Migrated knob prefs v2");
			return 0;
		}

		if (len != sizeof(loader.prefs)) {
			LOG_ERR("Invalid knob prefs size: %d", len);
			return 0;
		}

		ret = read_cb(cb_arg, &loader.prefs, sizeof(loader.prefs));
		if (ret < 0 || (size_t)ret != sizeof(loader.prefs)) {
			LOG_ERR("Failed to read knob prefs: %d", ret);
			return 0;
		}

		knob_app_load_prefs(loader.prefs, ARRAY_SIZE(loader.prefs));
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
	ARG_UNUSED(layer_id);
	return KNOB_FUNCTION_KEYBIND;
}

static bool knob_utf8_valid(const char *label, size_t len)
{
	size_t i = 0;

	while (i < len) {
		uint8_t c = (uint8_t)label[i];
		size_t extra;

		if (c < 0x80) {
			i++;
			continue;
		} else if ((c & 0xE0) == 0xC0) {
			if (c < 0xC2) {
				return false;
			}
			extra = 1;
		} else if ((c & 0xF0) == 0xE0) {
			extra = 2;
		} else if ((c & 0xF8) == 0xF0) {
			if (c > 0xF4) {
				return false;
			}
			extra = 3;
		} else {
			return false;
		}

		if (i + extra >= len) {
			return false;
		}
		for (size_t j = 1; j <= extra; j++) {
			if (((uint8_t)label[i + j] & 0xC0) != 0x80) {
				return false;
			}
		}

		if (c == 0xE0 && (uint8_t)label[i + 1] < 0xA0) {
			return false;
		}
		if (c == 0xED && (uint8_t)label[i + 1] >= 0xA0) {
			return false;
		}
		if (c == 0xF0 && (uint8_t)label[i + 1] < 0x90) {
			return false;
		}
		if (c == 0xF4 && (uint8_t)label[i + 1] >= 0x90) {
			return false;
		}

		i += extra + 1;
	}

	return true;
}

bool knob_app_label_valid(const char *label)
{
	if (label == NULL) {
		return false;
	}

	size_t len = 0;
	while (len < KNOB_PREF_LABEL_LEN && label[len] != '\0') {
		len++;
	}

	if (len == 0 || len >= KNOB_PREF_LABEL_LEN) {
		return false;
	}

	return knob_utf8_valid(label, len);
}

bool knob_app_icon_valid(uint32_t icon)
{
	return icon >= KNOB_PREF_ICON_MIN && icon <= KNOB_PREF_ICON_MAX;
}

static void knob_app_copy_label(char dest[KNOB_PREF_LABEL_LEN], const char *src)
{
	memset(dest, 0, KNOB_PREF_LABEL_LEN);
	if (src == NULL || !knob_app_label_valid(src)) {
		return;
	}

	size_t len = 0;
	while (len < KNOB_PREF_LABEL_LEN - 1 && src[len] != '\0') {
		len++;
	}
	memcpy(dest, src, len);
}

static bool knob_mouse_key(uint32_t code)
{
#if defined(CONFIG_HW75_HID_MOUSE)
	return hid_mouse_is_mouse_key(code);
#else
	ARG_UNUSED(code);
	return false;
#endif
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
	if (code == 0 || code > 0x1FFF || knob_mouse_key(code)) {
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

uint32_t knob_app_qmk_keycode_to_zmk(uint32_t code)
{
	return qmk_keycode_to_zmk(code);
}

bool knob_app_keycode_valid(uint32_t code)
{
	if (code == 0) {
		return true;
	}
	if (knob_mouse_key(code)) {
		return true;
	}
	return qmk_keycode_to_zmk(code) != 0;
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
	if (layer_id >= KEYMAP_LAYERS_NUM || pref == NULL) {
		return;
	}

	struct knob_pref next = *pref;
	memcpy(next.name, knob_prefs[layer_id].name, KNOB_PREF_NAME_LEN);
	if (!knob_app_label_valid(next.label)) {
		knob_app_copy_label(next.label, knob_prefs[layer_id].label);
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
