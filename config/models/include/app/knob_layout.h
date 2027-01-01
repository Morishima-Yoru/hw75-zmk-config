/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define KNOB_LAYOUT_VERSION 3U
#define KNOB_LAYOUT_VERSION_V2 2U
#define KNOB_LAYOUT_VERSION_LEGACY 1U

bool knob_layout_entries_valid(const uint8_t *order, const uint8_t *disabled_flags, uint8_t layers);
int knob_layout_set(uint8_t *out_disabled, const uint8_t *order, uint8_t order_count,
		    const uint8_t *disabled_layers, uint8_t disabled_count, uint8_t layers);
uint8_t knob_layout_migrate(uint8_t *out_order, uint8_t *out_disabled, const uint8_t *order,
			    const uint8_t *disabled, uint8_t old_layers, uint8_t layers);
int knob_layout_first_enabled(const uint8_t *order, const uint8_t *disabled, uint8_t layers);
