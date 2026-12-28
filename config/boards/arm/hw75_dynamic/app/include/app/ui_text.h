/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <app/screen_config.h>

/* All on-screen OLED text goes through this module and follows the language
 * selected in the VIA screen settings. */

const char *ui_text_calibrating(void);
const char *ui_text_calibration_failed(void);
