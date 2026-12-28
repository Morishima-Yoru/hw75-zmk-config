/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <lvgl.h>

void screen_app_init(lv_obj_t *parent, lv_group_t *group);
void screen_app_set_page(uint8_t page);
uint8_t screen_app_get_page(void);
bool screen_app_handle_short_press(uint32_t key);
void screen_app_handle_long_press(uint32_t key);
void screen_app_handle_key_typed(uint32_t count);
void screen_app_refresh_language(void);
void screen_app_refresh_layout(void);
