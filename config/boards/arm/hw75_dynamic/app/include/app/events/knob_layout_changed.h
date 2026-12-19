/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <zephyr/kernel.h>
#include <zmk/event_manager.h>

struct app_knob_layout_changed {
	uint8_t version;
};

ZMK_EVENT_DECLARE(app_knob_layout_changed);
