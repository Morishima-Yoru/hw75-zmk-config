/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/knob_settings.h>

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <app/knob_layout.h>
#include <app/knob_text.h>
#include <app/qmk_keycode.h>

/* Bound matches knob_layout's 32-bit layer bitmask. */
#define KNOB_SETTINGS_MAX_LAYERS 32U

_Static_assert(sizeof(struct knob_pref) == KNOB_SETTINGS_PREF_SIZE,
	       "Knob pref size changed");
_Static_assert(sizeof(struct knob_settings_pref_v1) == KNOB_SETTINGS_PREF_V1_SIZE,
	       "Knob pref v1 size changed");
_Static_assert(sizeof(struct knob_settings_pref_v2) == KNOB_SETTINGS_PREF_V2_SIZE,
	       "Knob pref v2 size changed");

bool knob_settings_keycode_valid(uint32_t code, bool allow_mouse)
{
	if (code == 0) {
		return true;
	}
	if (allow_mouse && qmk_keycode_is_mouse(code)) {
		return true;
	}
	return qmk_keycode_to_zmk(code) != 0;
}

static void apply_record(struct knob_pref *pref, uint8_t mode, int32_t ppr, float torque_limit,
			 uint32_t key_up, uint32_t key_down, const char *label, uint32_t icon,
			 bool allow_mouse)
{
	pref->active = true;
	if ((uint32_t)mode <= KNOB_SETTINGS_MODE_MAX) {
		pref->mode = mode;
	}
	if (ppr > 0) {
		pref->ppr = ppr;
	}
	pref->torque_limit = torque_limit;
	if (knob_settings_keycode_valid(key_up, allow_mouse)) {
		pref->key_up = key_up;
	}
	if (knob_settings_keycode_valid(key_down, allow_mouse)) {
		pref->key_down = key_down;
	}
	if (knob_text_label_valid(label)) {
		knob_text_copy_label(pref->label, label);
	}
	if (knob_text_icon_valid(icon)) {
		pref->icon = icon;
	}
}

static void apply_loaded_record(struct knob_pref *prefs, uint8_t target, uint8_t mode,
				int32_t ppr, float torque_limit, uint32_t key_up,
				uint32_t key_down, const char *label, uint32_t icon,
				bool allow_mouse)
{
	struct knob_pref next = prefs[target];

	apply_record(&next, mode, ppr, torque_limit, key_up, key_down, label, icon,
		     allow_mouse);
	prefs[target] = next;
}

static uint8_t resolve_target(const char *name, const struct knob_pref *prefs, uint8_t layers,
			      uint8_t fallback)
{
	for (uint8_t j = 0; j < layers; j++) {
		/* Names may fill the whole fixed buffer without a trailing NUL. */
		if (strncmp(name, prefs[j].name, KNOB_PREF_NAME_LEN) == 0) {
			return j;
		}
	}
	return fallback;
}

enum knob_settings_layout_result
knob_settings_layout_decode(const uint8_t *data, size_t len, uint8_t *order, uint8_t *disabled,
			    uint8_t layers, uint8_t legacy_layers, uint8_t *keep_layer)
{
	if (data == NULL || order == NULL || disabled == NULL || layers == 0 ||
	    layers > KNOB_SETTINGS_MAX_LAYERS || legacy_layers >= layers) {
		return KNOB_SETTINGS_LAYOUT_INVALID_SIZE;
	}

	size_t legacy_len = 1U + 2U * (size_t)legacy_layers;
	size_t current_len = 1U + 2U * (size_t)layers;

	if (len == legacy_len) {
		const uint8_t *legacy_order = data + 1;
		const uint8_t *legacy_disabled = data + 1 + legacy_layers;

		if (data[0] != KNOB_LAYOUT_VERSION_LEGACY ||
		    !knob_layout_entries_valid(legacy_order, legacy_disabled, legacy_layers)) {
			return KNOB_SETTINGS_LAYOUT_INVALID_DATA;
		}

		uint8_t keep = knob_layout_migrate(order, disabled, legacy_order,
						   legacy_disabled, legacy_layers, layers);

		if (keep_layer != NULL) {
			*keep_layer = keep;
		}
		return KNOB_SETTINGS_LAYOUT_MIGRATED_V1;
	}

	if (len != current_len) {
		return KNOB_SETTINGS_LAYOUT_INVALID_SIZE;
	}

	const uint8_t *record_order = data + 1;
	const uint8_t *record_disabled = data + 1 + layers;

	if (data[0] == KNOB_LAYOUT_VERSION) {
		if (!knob_layout_entries_valid(record_order, record_disabled, layers)) {
			return KNOB_SETTINGS_LAYOUT_INVALID_DATA;
		}

		memcpy(order, record_order, layers);
		memcpy(disabled, record_disabled, layers);
		return KNOB_SETTINGS_LAYOUT_CURRENT;
	}

	if (data[0] == KNOB_LAYOUT_VERSION_V2) {
		if (!knob_layout_entries_valid(record_order, record_disabled, layers)) {
			return KNOB_SETTINGS_LAYOUT_INVALID_DATA;
		}

		uint8_t keep = knob_layout_migrate(order, disabled, record_order,
						   record_disabled, layers, layers);

		if (keep_layer != NULL) {
			*keep_layer = keep;
		}
		return KNOB_SETTINGS_LAYOUT_MIGRATED_V2;
	}

	return KNOB_SETTINGS_LAYOUT_INVALID_DATA;
}

enum knob_settings_prefs_result
knob_settings_prefs_decode(const uint8_t *data, size_t len, struct knob_pref *prefs,
			   uint8_t layers, uint8_t legacy_layers, bool allow_mouse)
{
	if (data == NULL || prefs == NULL || layers == 0 || layers > KNOB_SETTINGS_MAX_LAYERS ||
	    legacy_layers >= layers) {
		return KNOB_SETTINGS_PREFS_INVALID_SIZE;
	}

	size_t v1_len = sizeof(struct knob_settings_pref_v1) * (size_t)legacy_layers;
	size_t v2_len = sizeof(struct knob_settings_pref_v2) * (size_t)layers;
	size_t current_len = sizeof(struct knob_pref) * (size_t)layers;

	if (len == v1_len) {
		uint32_t applied = 0;

		/* Each record starts from its target's DT default; the last one wins. */
		for (int i = (int)legacy_layers - 1; i >= 0; i--) {
			struct knob_settings_pref_v1 record;

			memcpy(&record, data + (size_t)i * sizeof(record), sizeof(record));
			if (!record.active) {
				continue;
			}

			uint8_t target = resolve_target(record.name, prefs, layers, (uint8_t)i);
			if ((applied & (1U << target)) != 0) {
				continue;
			}

			/* V1 records carry neither key bindings nor text/icon. */
			apply_loaded_record(prefs, target, record.mode, record.ppr,
					    record.torque_limit, 0, 0, NULL, 0, allow_mouse);
			applied |= 1U << target;
		}
		return KNOB_SETTINGS_PREFS_MIGRATED_V1;
	}

	if (len == v2_len) {
		uint32_t applied = 0;

		for (int i = (int)layers - 1; i >= 0; i--) {
			struct knob_settings_pref_v2 record;

			memcpy(&record, data + (size_t)i * sizeof(record), sizeof(record));
			if (!record.active) {
				continue;
			}

			uint8_t target = resolve_target(record.name, prefs, layers, (uint8_t)i);
			if ((applied & (1U << target)) != 0) {
				continue;
			}

			/* V2 records carry key bindings but no label or icon. */
			apply_loaded_record(prefs, target, record.mode, record.ppr,
					    record.torque_limit, record.key_up,
					    record.key_down, NULL, 0, allow_mouse);
			applied |= 1U << target;
		}
		return KNOB_SETTINGS_PREFS_MIGRATED_V2;
	}

	if (len == current_len) {
		for (uint8_t i = 0; i < layers; i++) {
			struct knob_pref record;

			memcpy(&record, data + (size_t)i * sizeof(record), sizeof(record));
			if (!record.active) {
				continue;
			}

			apply_loaded_record(prefs, i, record.mode, record.ppr,
					    record.torque_limit, record.key_up, record.key_down,
					    record.label, record.icon, allow_mouse);
		}
		return KNOB_SETTINGS_PREFS_CURRENT;
	}

	return KNOB_SETTINGS_PREFS_INVALID_SIZE;
}

bool knob_settings_pref_update(struct knob_pref *pref, const struct knob_pref_update *update,
			       const float *default_torque_limits, uint8_t limit_count,
			       bool allow_mouse)
{
	if (pref == NULL || update == NULL) {
		return false;
	}

	struct knob_pref next = *pref;

	if (update->has_mode) {
		if (update->mode > KNOB_SETTINGS_MODE_MAX) {
			return false;
		}
		if ((!pref->active || update->mode != (uint32_t)pref->mode) && update->mode > 0) {
			if (default_torque_limits == NULL ||
			    update->mode >= (uint32_t)limit_count) {
				return false;
			}
			next.torque_limit = default_torque_limits[update->mode];
		}
		next.mode = (uint8_t)update->mode;
	}
	if (update->has_ppr) {
		if (update->ppr == 0 || update->ppr > (uint32_t)INT32_MAX) {
			return false;
		}
		next.ppr = (int32_t)update->ppr;
	}
	if (update->has_torque_limit) {
		next.torque_limit = update->torque_limit;
	}
	if (update->has_label) {
		if (!knob_text_label_valid(update->label)) {
			return false;
		}
		knob_text_copy_label(next.label, update->label);
	}
	if (update->has_icon) {
		if (!knob_text_icon_valid(update->icon)) {
			return false;
		}
		next.icon = update->icon;
	}
	if (update->has_key_up) {
		if (!knob_settings_keycode_valid(update->key_up, allow_mouse)) {
			return false;
		}
		next.key_up = update->key_up;
	}
	if (update->has_key_down) {
		if (!knob_settings_keycode_valid(update->key_down, allow_mouse)) {
			return false;
		}
		next.key_down = update->key_down;
	}

	if (!update->preserve_active) {
		next.active = true;
	}
	*pref = next;
	return true;
}
