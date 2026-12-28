/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/ui_text.h>

#include "strings.h"

const char *ui_text_calibrating(void)
{
	switch (screen_config_language_get()) {
	case APP_SCREEN_LANGUAGE_ZH_HANT:
		return STRING_KNOB_CALIB_ZH_HANT;
	case APP_SCREEN_LANGUAGE_ZH_HANS:
		return STRING_KNOB_CALIB_ZH_HANS;
	default:
		return STRING_KNOB_CALIB_EN;
	}
}

const char *ui_text_calibration_failed(void)
{
	switch (screen_config_language_get()) {
	case APP_SCREEN_LANGUAGE_ZH_HANT:
		return STRING_KNOB_CALIB_FAIL_ZH_HANT;
	case APP_SCREEN_LANGUAGE_ZH_HANS:
		return STRING_KNOB_CALIB_FAIL_ZH_HANS;
	default:
		return STRING_KNOB_CALIB_FAIL_EN;
	}
}
