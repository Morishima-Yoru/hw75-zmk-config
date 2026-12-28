/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>
#include <lvgl.h>

void pet_status_init(lv_obj_t *parent);
void pet_status_page_enter(void);
void pet_status_page_leave(void);
void pet_status_count_keys(uint32_t count);
void pet_status_request_pet(void);
