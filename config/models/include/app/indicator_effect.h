/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

#include <app/indicator.h>

struct indicator_rgb {
	uint8_t r;
	uint8_t g;
	uint8_t b;
};

struct indicator_rgb indicator_effect_frame(const struct indicator_settings *settings,
					    uint32_t elapsed_ms, bool busy);
