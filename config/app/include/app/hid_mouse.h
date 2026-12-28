/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

int hid_mouse_wheel_report(int direction, bool pressed);
bool hid_mouse_is_mouse_key(uint32_t qmk_code);
int hid_mouse_key_report(uint32_t qmk_code, bool pressed);
