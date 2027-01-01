/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>

#include <app/pet_model.h>

#define PET_CAT_WIDTH 32
#define PET_CAT_HEIGHT 64
#define PET_CAT_STRIDE (PET_CAT_WIDTH / 8)
#define PET_CAT_FRAME_BYTES (PET_CAT_STRIDE * PET_CAT_HEIGHT)
#define PET_CAT_FRAME_COUNT 8

extern const uint8_t pet_cat_frames[PET_CAT_FRAME_COUNT][PET_CAT_FRAME_BYTES];
