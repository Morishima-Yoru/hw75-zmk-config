/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/indicator_settings.h>

#include <string.h>

_Static_assert(sizeof(struct indicator_settings_legacy) == INDICATOR_SETTINGS_LEGACY_SIZE,
	       "Legacy indicator settings size changed");
_Static_assert(sizeof(struct indicator_settings_old) == INDICATOR_SETTINGS_OLD_SIZE,
	       "Old indicator settings size changed");
_Static_assert(sizeof(struct indicator_settings_v2) == INDICATOR_SETTINGS_V2_SIZE,
	       "Indicator settings size changed");

bool indicator_settings_brightness_valid(uint32_t brightness)
{
	return brightness <= (uint32_t)INDICATOR_SETTINGS_BRIGHTNESS_MAX;
}

bool indicator_settings_hue_valid(uint32_t hue)
{
	return hue <= (uint32_t)INDICATOR_SETTINGS_HUE_MAX;
}

bool indicator_settings_saturation_valid(uint32_t saturation)
{
	return saturation <= (uint32_t)INDICATOR_SETTINGS_SATURATION_MAX;
}

bool indicator_settings_effect_valid(uint32_t effect)
{
	return effect <= (uint32_t)INDICATOR_SETTINGS_EFFECT_MAX;
}

bool indicator_settings_update_valid(const struct indicator_settings_update *update)
{
	if (update == NULL) {
		return false;
	}

	if (update->has_brightness && !indicator_settings_brightness_valid(update->brightness)) {
		return false;
	}
	if (update->has_hue && !indicator_settings_hue_valid(update->hue)) {
		return false;
	}
	if (update->has_saturation &&
	    !indicator_settings_saturation_valid(update->saturation)) {
		return false;
	}
	if (update->has_effect && !indicator_settings_effect_valid(update->effect)) {
		return false;
	}

	return true;
}

uint16_t indicator_settings_normalize_hue(uint16_t hue)
{
	return hue <= INDICATOR_SETTINGS_HUE_MAX ? hue : INDICATOR_SETTINGS_DEFAULT_HUE;
}

uint8_t indicator_settings_normalize_saturation(uint8_t saturation)
{
	return saturation <= INDICATOR_SETTINGS_SATURATION_MAX
		       ? saturation
		       : INDICATOR_SETTINGS_DEFAULT_SATURATION;
}

uint8_t indicator_settings_normalize_effect(uint8_t effect)
{
	return effect <= INDICATOR_SETTINGS_EFFECT_MAX ? effect : INDICATOR_SETTINGS_DEFAULT_EFFECT;
}

uint8_t indicator_settings_normalize_brightness(uint16_t brightness, uint8_t default_brightness)
{
	return brightness <= INDICATOR_SETTINGS_BRIGHTNESS_MAX ? (uint8_t)brightness
							       : default_brightness;
}

enum indicator_settings_decode_result indicator_settings_decode(const uint8_t *data, size_t len,
							       uint8_t default_brightness,
							       struct indicator_settings *out)
{
	if (data == NULL || out == NULL) {
		return INDICATOR_SETTINGS_DECODE_INVALID_SIZE;
	}

	if (len == sizeof(struct indicator_settings_legacy)) {
		struct indicator_settings_legacy legacy;

		memcpy(&legacy, data, sizeof(legacy));

		out->enable = legacy.enable;
		out->brightness = legacy.brightness_active;
		out->hue = INDICATOR_SETTINGS_DEFAULT_HUE;
		out->saturation = INDICATOR_SETTINGS_DEFAULT_SATURATION;
		out->effect = INDICATOR_SETTINGS_DEFAULT_EFFECT;

		return INDICATOR_SETTINGS_DECODE_OK;
	}

	if (len == sizeof(struct indicator_settings_old)) {
		struct indicator_settings_old old;

		memcpy(&old, data, sizeof(old));

		out->enable = old.enable;
		out->brightness = old.brightness_active;
		out->hue = indicator_settings_normalize_hue(old.hue);
		out->saturation = indicator_settings_normalize_saturation(old.saturation);
		out->effect = INDICATOR_SETTINGS_DEFAULT_EFFECT;

		return INDICATOR_SETTINGS_DECODE_OK;
	}

	if (len != sizeof(struct indicator_settings_v2)) {
		return INDICATOR_SETTINGS_DECODE_INVALID_SIZE;
	}

	struct indicator_settings_v2 stored;

	memcpy(&stored, data, sizeof(stored));

	if (stored.version != INDICATOR_SETTINGS_VERSION) {
		return INDICATOR_SETTINGS_DECODE_UNSUPPORTED_VERSION;
	}

	out->enable = stored.enable;
	out->brightness =
		indicator_settings_normalize_brightness(stored.brightness, default_brightness);
	out->hue = indicator_settings_normalize_hue(stored.hue);
	out->saturation = indicator_settings_normalize_saturation(stored.saturation);
	out->effect = indicator_settings_normalize_effect(stored.effect);

	return INDICATOR_SETTINGS_DECODE_OK;
}
