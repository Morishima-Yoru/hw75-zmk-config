/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>
#include <lvgl.h>

void vu_meter_init(lv_obj_t *parent);
void vu_meter_page_enter(void);
void vu_meter_page_leave(void);
void vu_meter_count_keys(uint32_t count);
void vu_meter_request_clear_peak(void);
void vu_meter_on_style_changed(void);
