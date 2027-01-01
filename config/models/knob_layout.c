/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <app/knob_layout.h>

static bool knob_order_valid(const uint8_t *order, uint8_t count, uint8_t layers)
{
	uint32_t seen = 0;

	for (uint8_t i = 0; i < count; i++) {
		uint8_t layer = order[i];

		if (layer >= layers || (seen & (1U << layer)) != 0) {
			return false;
		}
		seen |= 1U << layer;
	}

	return true;
}

bool knob_layout_entries_valid(const uint8_t *order, const uint8_t *disabled_flags, uint8_t layers)
{
	if (!knob_order_valid(order, layers, layers)) {
		return false;
	}

	for (uint8_t i = 0; i < layers; i++) {
		if (disabled_flags[i] > 1) {
			return false;
		}
	}

	return true;
}

int knob_layout_set(uint8_t *out_disabled, const uint8_t *order, uint8_t order_count,
		    const uint8_t *disabled_layers, uint8_t disabled_count, uint8_t layers)
{
	if (out_disabled == NULL || order == NULL || order_count != layers ||
	    (disabled_count > 0 && disabled_layers == NULL)) {
		return -EINVAL;
	}
	if (!knob_order_valid(order, order_count, layers)) {
		return -EINVAL;
	}

	for (uint8_t i = 0; i < disabled_count; i++) {
		if (disabled_layers[i] >= layers) {
			return -EINVAL;
		}
	}

	memset(out_disabled, 0, layers);
	for (uint8_t i = 0; i < disabled_count; i++) {
		out_disabled[disabled_layers[i]] = 1;
	}

	return 0;
}

uint8_t knob_layout_migrate(uint8_t *out_order, uint8_t *out_disabled, const uint8_t *order,
			    const uint8_t *disabled, uint8_t old_layers, uint8_t layers)
{
	uint8_t pos = 0;
	uint8_t keep = 0;
	bool found = false;

	/* The legacy keybind slot is the only pre-v3 slot that emits keys. */
	if (old_layers == layers && layers > 0 && !disabled[layers - 1]) {
		keep = layers - 1;
		found = true;
	}

	for (uint8_t i = 0; i < old_layers; i++) {
		uint8_t layer = order[i];

		out_order[pos++] = layer;
		if (!found && !disabled[layer]) {
			keep = layer;
			found = true;
		}
	}

	for (uint8_t layer = old_layers; layer < layers; layer++) {
		out_order[pos++] = layer;
	}

	for (uint8_t layer = 0; layer < layers; layer++) {
		out_disabled[layer] = layer == keep ? 0 : 1;
	}

	return keep;
}

int knob_layout_first_enabled(const uint8_t *order, const uint8_t *disabled, uint8_t layers)
{
	for (uint8_t i = 0; i < layers; i++) {
		uint8_t layer = order[i];

		if (layer < layers && !disabled[layer]) {
			return layer;
		}
	}

	return -1;
}
