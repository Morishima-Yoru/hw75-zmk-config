/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/indicator_effect.h>

#include <stdint.h>

#include "test.h"

#define CHECK_RGB(color, r_, g_, b_)                                                               \
	do {                                                                                       \
		struct indicator_rgb rgb_ = (color);                                               \
		CHECK_EQ(rgb_.r, r_);                                                              \
		CHECK_EQ(rgb_.g, g_);                                                              \
		CHECK_EQ(rgb_.b, b_);                                                              \
	} while (0)

static struct indicator_settings make_settings(uint8_t brightness, uint16_t hue, uint8_t saturation,
					       uint8_t effect)
{
	struct indicator_settings settings = {
		.enable = true,
		.brightness = brightness,
		.hue = hue,
		.saturation = saturation,
		.effect = effect,
	};

	return settings;
}

static void test_solid_colors(void)
{
	struct indicator_settings settings = make_settings(255, 0, 100, INDICATOR_EFFECT_SOLID);

	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 255, 0, 0);

	settings.hue = 120;
	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 0, 255, 0);

	settings.hue = 240;
	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 0, 0, 255);

	settings.hue = 60;
	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 255, 255, 0);

	settings.hue = 0;
	settings.saturation = 50;
	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 255, 127, 127);

	settings.hue = 200;
	settings.saturation = 0;
	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 255, 255, 255);
}

static void test_solid_brightness_and_busy(void)
{
	struct indicator_settings settings = make_settings(128, 120, 100, INDICATOR_EFFECT_SOLID);

	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 0, 128, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 0, true), 128, 0, 0);

	settings.hue = 0;
	settings.saturation = 50;
	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 128, 63, 63);
}

static void test_breathe(void)
{
	struct indicator_settings settings = make_settings(255, 0, 100, INDICATOR_EFFECT_BREATHE);

	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 38, 0, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 600, false), 145, 0, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 1200, false), 255, 0, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 1800, false), 145, 0, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 2400, false), 38, 0, 0);

	settings.hue = 120;
	settings.saturation = 50;
	CHECK_RGB(indicator_effect_frame(&settings, 0, true), 38, 0, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 600, true), 145, 0, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 1200, true), 255, 0, 0);
}

static void test_spectrum(void)
{
	struct indicator_settings settings = make_settings(255, 0, 100, INDICATOR_EFFECT_SPECTRUM);

	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 255, 0, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 1000, false), 127, 255, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 4000, false), 255, 0, 0);

	settings.hue = 300;
	CHECK_RGB(indicator_effect_frame(&settings, 1000, false), 255, 127, 0);

	settings = make_settings(200, 120, 50, INDICATOR_EFFECT_SPECTRUM);
	CHECK_RGB(indicator_effect_frame(&settings, 1000, true), 200, 0, 0);
}

static void test_swirl(void)
{
	struct indicator_settings settings = make_settings(255, 0, 100, INDICATOR_EFFECT_SWIRL);

	CHECK_RGB(indicator_effect_frame(&settings, 0, false), 76, 0, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 600, false), 50, 255, 0);

	settings.hue = 300;
	CHECK_RGB(indicator_effect_frame(&settings, 1000, false), 0, 135, 0);

	settings = make_settings(255, 120, 50, INDICATOR_EFFECT_SWIRL);
	CHECK_RGB(indicator_effect_frame(&settings, 0, true), 76, 0, 0);
	CHECK_RGB(indicator_effect_frame(&settings, 600, true), 255, 0, 0);

	settings.brightness = 128;
	CHECK_RGB(indicator_effect_frame(&settings, 600, true), 128, 0, 0);
}

static void test_unknown_effect_falls_back_to_solid(void)
{
	struct indicator_settings settings = make_settings(255, 120, 100, 4);

	CHECK_RGB(indicator_effect_frame(&settings, 600, false), 0, 255, 0);

	settings.effect = 255;
	CHECK_RGB(indicator_effect_frame(&settings, 600, false), 0, 255, 0);
}

static void test_large_elapsed(void)
{
	struct indicator_settings settings = make_settings(255, 0, 100, INDICATOR_EFFECT_BREATHE);

	CHECK_RGB(indicator_effect_frame(&settings, UINT32_MAX, false), 163, 0, 0);

	settings.effect = INDICATOR_EFFECT_SPECTRUM;
	CHECK_RGB(indicator_effect_frame(&settings, 4294965000u, false), 127, 255, 0);

	settings.effect = INDICATOR_EFFECT_SWIRL;
	CHECK_RGB(indicator_effect_frame(&settings, 4294965000u, false), 0, 255, 255);
}

int main(void)
{
	test_solid_colors();
	test_solid_brightness_and_busy();
	test_breathe();
	test_spectrum();
	test_swirl();
	test_unknown_effect_falls_back_to_solid();
	test_large_elapsed();

	TEST_RETURN();
}
