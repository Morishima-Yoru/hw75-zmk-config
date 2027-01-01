/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <string.h>

#include <app/indicator_settings.h>

#include "test.h"

static struct indicator_settings make_settings(bool enable, uint8_t brightness, uint16_t hue,
					       uint8_t saturation, uint8_t effect)
{
	struct indicator_settings settings = {
		.enable = enable,
		.brightness = brightness,
		.hue = hue,
		.saturation = saturation,
		.effect = effect,
	};

	return settings;
}

static void check_settings(const struct indicator_settings *settings, bool enable,
			   uint8_t brightness, uint16_t hue, uint8_t saturation, uint8_t effect)
{
	CHECK_EQ(settings->enable, enable);
	CHECK_EQ(settings->brightness, brightness);
	CHECK_EQ(settings->hue, hue);
	CHECK_EQ(settings->saturation, saturation);
	CHECK_EQ(settings->effect, effect);
}

static void test_constants_and_layout(void)
{
	CHECK_EQ(INDICATOR_SETTINGS_VERSION, 2);
	CHECK_EQ(INDICATOR_SETTINGS_LEGACY_SIZE, 3);
	CHECK_EQ(INDICATOR_SETTINGS_OLD_SIZE, 8);
	CHECK_EQ(INDICATOR_SETTINGS_V2_SIZE, 10);

	CHECK_EQ(INDICATOR_SETTINGS_DEFAULT_HUE, 120);
	CHECK_EQ(INDICATOR_SETTINGS_DEFAULT_SATURATION, 100);
	CHECK_EQ(INDICATOR_SETTINGS_DEFAULT_EFFECT, INDICATOR_EFFECT_SOLID);

	CHECK_EQ(INDICATOR_SETTINGS_BRIGHTNESS_MAX, 255);
	CHECK_EQ(INDICATOR_SETTINGS_HUE_MAX, 359);
	CHECK_EQ(INDICATOR_SETTINGS_SATURATION_MAX, 100);
	CHECK_EQ(INDICATOR_SETTINGS_EFFECT_MAX, INDICATOR_EFFECT_SWIRL);

	CHECK_EQ(sizeof(struct indicator_settings_legacy), INDICATOR_SETTINGS_LEGACY_SIZE);
	CHECK_EQ(sizeof(struct indicator_settings_old), INDICATOR_SETTINGS_OLD_SIZE);
	CHECK_EQ(sizeof(struct indicator_settings_v2), INDICATOR_SETTINGS_V2_SIZE);

	CHECK_EQ(offsetof(struct indicator_settings_legacy, enable), 0);
	CHECK_EQ(offsetof(struct indicator_settings_legacy, brightness_active), 1);
	CHECK_EQ(offsetof(struct indicator_settings_legacy, brightness_inactive), 2);

	CHECK_EQ(offsetof(struct indicator_settings_old, enable), 0);
	CHECK_EQ(offsetof(struct indicator_settings_old, brightness_active), 1);
	CHECK_EQ(offsetof(struct indicator_settings_old, brightness_inactive), 2);
	CHECK_EQ(offsetof(struct indicator_settings_old, hue), 4);
	CHECK_EQ(offsetof(struct indicator_settings_old, saturation), 6);

	CHECK_EQ(offsetof(struct indicator_settings_v2, version), 0);
	CHECK_EQ(offsetof(struct indicator_settings_v2, enable), 1);
	CHECK_EQ(offsetof(struct indicator_settings_v2, brightness), 2);
	CHECK_EQ(offsetof(struct indicator_settings_v2, hue), 4);
	CHECK_EQ(offsetof(struct indicator_settings_v2, saturation), 6);
	CHECK_EQ(offsetof(struct indicator_settings_v2, effect), 7);
	CHECK_EQ(offsetof(struct indicator_settings_v2, reserved), 8);
}

static void test_validation_edges(void)
{
	CHECK_EQ(indicator_settings_brightness_valid(0), true);
	CHECK_EQ(indicator_settings_brightness_valid(255), true);
	CHECK_EQ(indicator_settings_brightness_valid(256), false);
	CHECK_EQ(indicator_settings_brightness_valid(UINT32_MAX), false);

	CHECK_EQ(indicator_settings_hue_valid(0), true);
	CHECK_EQ(indicator_settings_hue_valid(359), true);
	CHECK_EQ(indicator_settings_hue_valid(360), false);
	CHECK_EQ(indicator_settings_hue_valid(UINT32_MAX), false);

	CHECK_EQ(indicator_settings_saturation_valid(0), true);
	CHECK_EQ(indicator_settings_saturation_valid(100), true);
	CHECK_EQ(indicator_settings_saturation_valid(101), false);
	CHECK_EQ(indicator_settings_saturation_valid(UINT32_MAX), false);

	CHECK_EQ(indicator_settings_effect_valid(INDICATOR_EFFECT_SOLID), true);
	CHECK_EQ(indicator_settings_effect_valid(INDICATOR_EFFECT_BREATHE), true);
	CHECK_EQ(indicator_settings_effect_valid(INDICATOR_EFFECT_SPECTRUM), true);
	CHECK_EQ(indicator_settings_effect_valid(INDICATOR_EFFECT_SWIRL), true);
	CHECK_EQ(indicator_settings_effect_valid(INDICATOR_EFFECT_SWIRL + 1), false);
	CHECK_EQ(indicator_settings_effect_valid(UINT32_MAX), false);
}

static void test_update_validation(void)
{
	struct indicator_settings_update update;

	CHECK_EQ(indicator_settings_update_valid(NULL), false);

	memset(&update, 0, sizeof(update));
	update.has_enable = true;
	update.enable = true;
	CHECK_EQ(indicator_settings_update_valid(&update), true);

	memset(&update, 0, sizeof(update));
	update.has_brightness = true;
	update.brightness = 255;
	CHECK_EQ(indicator_settings_update_valid(&update), true);
	update.brightness = 256;
	CHECK_EQ(indicator_settings_update_valid(&update), false);

	memset(&update, 0, sizeof(update));
	update.has_hue = true;
	update.hue = 359;
	CHECK_EQ(indicator_settings_update_valid(&update), true);
	update.hue = 360;
	CHECK_EQ(indicator_settings_update_valid(&update), false);

	memset(&update, 0, sizeof(update));
	update.has_saturation = true;
	update.saturation = 100;
	CHECK_EQ(indicator_settings_update_valid(&update), true);
	update.saturation = 101;
	CHECK_EQ(indicator_settings_update_valid(&update), false);

	memset(&update, 0, sizeof(update));
	update.has_effect = true;
	update.effect = INDICATOR_EFFECT_SWIRL;
	CHECK_EQ(indicator_settings_update_valid(&update), true);
	update.effect = INDICATOR_EFFECT_SWIRL + 1;
	CHECK_EQ(indicator_settings_update_valid(&update), false);

	/* Absent fields are ignored even when their values are out of range. */
	memset(&update, 0, sizeof(update));
	update.enable = true;
	update.brightness = 999;
	update.hue = 999;
	update.saturation = 999;
	update.effect = 999;
	CHECK_EQ(indicator_settings_update_valid(&update), true);

	/* A combined request is rejected as a whole when any present field is invalid. */
	memset(&update, 0, sizeof(update));
	update.has_enable = true;
	update.enable = true;
	update.has_brightness = true;
	update.brightness = 128;
	update.has_hue = true;
	update.hue = 360;
	update.has_saturation = true;
	update.saturation = 50;
	update.has_effect = true;
	update.effect = INDICATOR_EFFECT_SWIRL;
	CHECK_EQ(indicator_settings_update_valid(&update), false);

	update.hue = 359;
	CHECK_EQ(indicator_settings_update_valid(&update), true);

	update.brightness = 256;
	CHECK_EQ(indicator_settings_update_valid(&update), false);

	update.brightness = 0;
	update.saturation = 101;
	CHECK_EQ(indicator_settings_update_valid(&update), false);

	update.saturation = 100;
	update.effect = INDICATOR_EFFECT_SWIRL + 1;
	CHECK_EQ(indicator_settings_update_valid(&update), false);
}

static void test_normalization(void)
{
	CHECK_EQ(indicator_settings_normalize_hue(0), 0);
	CHECK_EQ(indicator_settings_normalize_hue(120), 120);
	CHECK_EQ(indicator_settings_normalize_hue(359), 359);
	CHECK_EQ(indicator_settings_normalize_hue(360), INDICATOR_SETTINGS_DEFAULT_HUE);
	CHECK_EQ(indicator_settings_normalize_hue(65535), INDICATOR_SETTINGS_DEFAULT_HUE);

	CHECK_EQ(indicator_settings_normalize_saturation(0), 0);
	CHECK_EQ(indicator_settings_normalize_saturation(100), 100);
	CHECK_EQ(indicator_settings_normalize_saturation(101),
		 INDICATOR_SETTINGS_DEFAULT_SATURATION);
	CHECK_EQ(indicator_settings_normalize_saturation(255),
		 INDICATOR_SETTINGS_DEFAULT_SATURATION);

	CHECK_EQ(indicator_settings_normalize_effect(INDICATOR_EFFECT_SOLID),
		 INDICATOR_EFFECT_SOLID);
	CHECK_EQ(indicator_settings_normalize_effect(INDICATOR_EFFECT_BREATHE),
		 INDICATOR_EFFECT_BREATHE);
	CHECK_EQ(indicator_settings_normalize_effect(INDICATOR_EFFECT_SPECTRUM),
		 INDICATOR_EFFECT_SPECTRUM);
	CHECK_EQ(indicator_settings_normalize_effect(INDICATOR_EFFECT_SWIRL),
		 INDICATOR_EFFECT_SWIRL);
	CHECK_EQ(indicator_settings_normalize_effect(INDICATOR_EFFECT_SWIRL + 1),
		 INDICATOR_SETTINGS_DEFAULT_EFFECT);
	CHECK_EQ(indicator_settings_normalize_effect(255), INDICATOR_SETTINGS_DEFAULT_EFFECT);

	CHECK_EQ(indicator_settings_normalize_brightness(0, 42), 0);
	CHECK_EQ(indicator_settings_normalize_brightness(128, 42), 128);
	CHECK_EQ(indicator_settings_normalize_brightness(255, 42), 255);
	CHECK_EQ(indicator_settings_normalize_brightness(256, 42), 42);
	CHECK_EQ(indicator_settings_normalize_brightness(65535, 42), 42);
	CHECK_EQ(indicator_settings_normalize_brightness(256, 0), 0);
}

static void test_decode_legacy(void)
{
	const uint8_t legacy_enabled[] = { 0x01, 0xC8, 0x0A };
	const uint8_t legacy_disabled[] = { 0x00, 0x05, 0xFF };
	struct indicator_settings out;

	out = make_settings(false, 0, 0, 0, 0);
	CHECK_EQ(indicator_settings_decode(legacy_enabled, sizeof(legacy_enabled), 77, &out),
		 INDICATOR_SETTINGS_DECODE_OK);
	check_settings(&out, true, 200, INDICATOR_SETTINGS_DEFAULT_HUE,
		       INDICATOR_SETTINGS_DEFAULT_SATURATION, INDICATOR_SETTINGS_DEFAULT_EFFECT);

	out = make_settings(false, 0, 0, 0, 0);
	CHECK_EQ(indicator_settings_decode(legacy_disabled, sizeof(legacy_disabled), 77, &out),
		 INDICATOR_SETTINGS_DECODE_OK);
	check_settings(&out, false, 5, INDICATOR_SETTINGS_DEFAULT_HUE,
		       INDICATOR_SETTINGS_DEFAULT_SATURATION, INDICATOR_SETTINGS_DEFAULT_EFFECT);
}

static void test_decode_old(void)
{
	/* Padding bytes are deliberately nonzero and must be ignored. */
	const uint8_t old_valid[] = { 0x01, 0x80, 0x0A, 0xEE, 0x2C, 0x01, 0x32, 0xDD };
	const uint8_t old_bounds[] = { 0x00, 0xFF, 0x00, 0x00, 0x67, 0x01, 0x64, 0x00 };
	const uint8_t old_fallback[] = { 0x01, 0x2A, 0x07, 0x00, 0x68, 0x01, 0x65, 0x00 };
	struct indicator_settings out;

	out = make_settings(false, 0, 0, 0, 0);
	CHECK_EQ(indicator_settings_decode(old_valid, sizeof(old_valid), 77, &out),
		 INDICATOR_SETTINGS_DECODE_OK);
	check_settings(&out, true, 128, 300, 50, INDICATOR_SETTINGS_DEFAULT_EFFECT);

	out = make_settings(true, 1, 1, 1, 1);
	CHECK_EQ(indicator_settings_decode(old_bounds, sizeof(old_bounds), 77, &out),
		 INDICATOR_SETTINGS_DECODE_OK);
	check_settings(&out, false, 255, 359, 100, INDICATOR_SETTINGS_DEFAULT_EFFECT);

	out = make_settings(false, 0, 0, 0, 0);
	CHECK_EQ(indicator_settings_decode(old_fallback, sizeof(old_fallback), 77, &out),
		 INDICATOR_SETTINGS_DECODE_OK);
	check_settings(&out, true, 42, INDICATOR_SETTINGS_DEFAULT_HUE,
		       INDICATOR_SETTINGS_DEFAULT_SATURATION, INDICATOR_SETTINGS_DEFAULT_EFFECT);
}

static void test_decode_v2(void)
{
	const uint8_t v2_valid[] = { 0x02, 0x01, 0x80, 0x00, 0x2C, 0x01, 0x32, 0x03, 0x00, 0x00 };
	const uint8_t v2_bounds[] = { 0x02, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0xAA, 0xBB };
	const uint8_t v2_max[] = { 0x02, 0x01, 0x00, 0x00, 0x67, 0x01, 0x64, 0x03, 0x00, 0x00 };
	const uint8_t v2_fallback[] = { 0x02, 0x00, 0x2C, 0x01, 0x68, 0x01, 0x65, 0xFE, 0xEF, 0xBE };
	const uint8_t v2_brightness_256[] = { 0x02, 0x01, 0x00, 0x01, 0x78, 0x00,
					      0x64, 0x00, 0x00, 0x00 };
	struct indicator_settings out;

	out = make_settings(false, 0, 0, 0, 0);
	CHECK_EQ(indicator_settings_decode(v2_valid, sizeof(v2_valid), 77, &out),
		 INDICATOR_SETTINGS_DECODE_OK);
	check_settings(&out, true, 128, 300, 50, INDICATOR_EFFECT_SWIRL);

	out = make_settings(true, 1, 1, 1, 1);
	CHECK_EQ(indicator_settings_decode(v2_bounds, sizeof(v2_bounds), 77, &out),
		 INDICATOR_SETTINGS_DECODE_OK);
	check_settings(&out, false, 255, 0, 0, INDICATOR_EFFECT_SOLID);

	out = make_settings(false, 0, 0, 0, 0);
	CHECK_EQ(indicator_settings_decode(v2_max, sizeof(v2_max), 77, &out),
		 INDICATOR_SETTINGS_DECODE_OK);
	check_settings(&out, true, 0, 359, 100, INDICATOR_EFFECT_SWIRL);

	out = make_settings(true, 1, 1, 1, 1);
	CHECK_EQ(indicator_settings_decode(v2_fallback, sizeof(v2_fallback), 77, &out),
		 INDICATOR_SETTINGS_DECODE_OK);
	check_settings(&out, false, 77, INDICATOR_SETTINGS_DEFAULT_HUE,
		       INDICATOR_SETTINGS_DEFAULT_SATURATION, INDICATOR_SETTINGS_DEFAULT_EFFECT);

	out = make_settings(false, 0, 0, 0, 0);
	CHECK_EQ(indicator_settings_decode(v2_brightness_256, sizeof(v2_brightness_256), 9, &out),
		 INDICATOR_SETTINGS_DECODE_OK);
	check_settings(&out, true, 9, 120, 100, INDICATOR_EFFECT_SOLID);
}

static void test_decode_invalid(void)
{
	const uint8_t v2_version_1[] = { 0x01, 0x01, 0xFF, 0x00, 0x2C, 0x01,
					 0x32, 0x03, 0x00, 0x00 };
	const uint8_t v2_version_3[] = { 0x03, 0x01, 0xFF, 0x00, 0x2C, 0x01,
					 0x32, 0x03, 0x00, 0x00 };
	const uint8_t payload[] = { 0x02, 0x01, 0x80, 0x00, 0x2C, 0x01,
				    0x32, 0x03, 0x00, 0x00, 0x11, 0x22 };
	const size_t invalid_sizes[] = { 0, 1, 2, 4, 5, 6, 7, 9, 11, 12 };
	struct indicator_settings sentinel = make_settings(true, 99, 299, 77, 2);
	struct indicator_settings out;

	out = sentinel;
	CHECK_EQ(indicator_settings_decode(v2_version_1, sizeof(v2_version_1), 77, &out),
		 INDICATOR_SETTINGS_DECODE_UNSUPPORTED_VERSION);
	check_settings(&out, sentinel.enable, sentinel.brightness, sentinel.hue,
		       sentinel.saturation, sentinel.effect);

	out = sentinel;
	CHECK_EQ(indicator_settings_decode(v2_version_3, sizeof(v2_version_3), 77, &out),
		 INDICATOR_SETTINGS_DECODE_UNSUPPORTED_VERSION);
	check_settings(&out, sentinel.enable, sentinel.brightness, sentinel.hue,
		       sentinel.saturation, sentinel.effect);

	for (size_t i = 0; i < sizeof(invalid_sizes) / sizeof(invalid_sizes[0]); i++) {
		out = sentinel;
		CHECK_EQ(indicator_settings_decode(payload, invalid_sizes[i], 77, &out),
			 INDICATOR_SETTINGS_DECODE_INVALID_SIZE);
		check_settings(&out, sentinel.enable, sentinel.brightness, sentinel.hue,
			       sentinel.saturation, sentinel.effect);
	}

	out = sentinel;
	CHECK_EQ(indicator_settings_decode(NULL, 10, 77, &out),
		 INDICATOR_SETTINGS_DECODE_INVALID_SIZE);
	check_settings(&out, sentinel.enable, sentinel.brightness, sentinel.hue,
		       sentinel.saturation, sentinel.effect);

	CHECK_EQ(indicator_settings_decode(payload, 10, 77, NULL),
		 INDICATOR_SETTINGS_DECODE_INVALID_SIZE);
}

int main(void)
{
	test_constants_and_layout();
	test_validation_edges();
	test_update_validation();
	test_normalization();
	test_decode_legacy();
	test_decode_old();
	test_decode_v2();
	test_decode_invalid();

	TEST_RETURN();
}
