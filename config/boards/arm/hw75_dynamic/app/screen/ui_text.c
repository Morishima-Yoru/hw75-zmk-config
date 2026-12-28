/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/ui_text.h>

#include <string.h>

#include <zephyr/sys/util.h>

#include "strings.h"

struct layer_translation {
	const char *label;
	const char *zh_hant;
	const char *zh_hans;
};

static const struct layer_translation layer_translations[] = {
	{"Volume", STRING_LAYER_VOL_ZH_HANT, STRING_LAYER_VOL_ZH_HANS},
	{"Scroll", STRING_LAYER_SCR_ZH_HANT, STRING_LAYER_SCR_ZH_HANS},
	{"Tasks", STRING_LAYER_TASKS_ZH_HANT, STRING_LAYER_TASKS_ZH_HANS},
	{"Up/Down", STRING_LAYER_ARROW_VER_ZH_HANT, STRING_LAYER_ARROW_VER_ZH_HANS},
	{"Left/Right", STRING_LAYER_ARROW_HOR_ZH_HANT, STRING_LAYER_ARROW_HOR_ZH_HANS},
	{"Keybind", STRING_LAYER_KEYBIND_ZH_HANT, STRING_LAYER_KEYBIND_ZH_HANS},
};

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

const char *ui_text_layer_name(const char *default_name)
{
	uint8_t language = screen_config_language_get();

	if (default_name == NULL || language == APP_SCREEN_LANGUAGE_EN) {
		return default_name;
	}

	for (size_t i = 0; i < ARRAY_SIZE(layer_translations); i++) {
		if (strcmp(default_name, layer_translations[i].label) == 0) {
			return language == APP_SCREEN_LANGUAGE_ZH_HANT
				       ? layer_translations[i].zh_hant
				       : layer_translations[i].zh_hans;
		}
	}

	return default_name;
}
