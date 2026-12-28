/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>

#define PET_CAT_WIDTH 32
#define PET_CAT_HEIGHT 64
#define PET_CAT_STRIDE (PET_CAT_WIDTH / 8)
#define PET_CAT_FRAME_BYTES (PET_CAT_STRIDE * PET_CAT_HEIGHT)
#define PET_CAT_FRAME_COUNT 8

enum pet_cat_frame {
	PET_FRAME_IDLE = 0,
	PET_FRAME_BLINK,
	PET_FRAME_EXCITED_0,
	PET_FRAME_EXCITED_1,
	PET_FRAME_SLEEP_0,
	PET_FRAME_SLEEP_1,
	PET_FRAME_LOVE_0,
	PET_FRAME_LOVE_1,
};

extern const uint8_t pet_cat_frames[PET_CAT_FRAME_COUNT][PET_CAT_FRAME_BYTES];
