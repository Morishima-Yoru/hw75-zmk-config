/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/indicator_effect.h>

#define INDICATOR_BREATHE_PERIOD_MS 2400
#define INDICATOR_SPECTRUM_PERIOD_MS 4000
#define INDICATOR_SWIRL_PERIOD_MS 2000
#define INDICATOR_SWIRL_PULSE_PERIOD_MS 1200
#define INDICATOR_BREATHE_MIN_PERCENT 15
#define INDICATOR_SWIRL_MIN_PERCENT 30

#define RGB(R, G, B)  ((struct indicator_rgb){.r = (R), .g = (G), .b = (B)})
#define BRI(rgb, bri) RGB(rgb.r *bri / 255, rgb.g * bri / 255, rgb.b * bri / 255)

static struct indicator_rgb hsb_to_rgb(uint16_t hue, uint8_t saturation)
{
	uint8_t sector = hue / 60;
	float s = saturation / 100.0f;
	float f = (float)hue / 360.0f * 6.0f - sector;
	float p = 1.0f - s;
	float q = 1.0f - f * s;
	float t = 1.0f - (1.0f - f) * s;
	float r = 0.0f, g = 0.0f, b = 0.0f;

	switch (sector % 6) {
	case 0:
		r = 1.0f;
		g = t;
		b = p;
		break;
	case 1:
		r = q;
		g = 1.0f;
		b = p;
		break;
	case 2:
		r = p;
		g = 1.0f;
		b = t;
		break;
	case 3:
		r = p;
		g = q;
		b = 1.0f;
		break;
	case 4:
		r = t;
		g = p;
		b = 1.0f;
		break;
	case 5:
		r = 1.0f;
		g = p;
		b = q;
		break;
	}

	return RGB((uint8_t)(r * 255.0f), (uint8_t)(g * 255.0f), (uint8_t)(b * 255.0f));
}

static uint8_t indicator_triangle_wave(uint32_t elapsed_ms, uint32_t period_ms)
{
	uint32_t phase = elapsed_ms % period_ms;
	uint32_t half = period_ms / 2;
	uint32_t value = phase < half ? phase : period_ms - phase;

	return (uint8_t)(value * 255 / half);
}

static uint8_t indicator_scale_brightness(uint8_t brightness, uint8_t min_percent, uint8_t wave)
{
	uint32_t percent = min_percent + (uint32_t)(100 - min_percent) * wave / 255;

	return (uint8_t)((uint32_t)brightness * percent / 100);
}

static uint16_t indicator_rotate_hue(uint16_t base, uint32_t elapsed_ms, uint32_t period_ms)
{
	uint32_t hue = (uint32_t)base + (elapsed_ms % period_ms) * 360 / period_ms;

	return (uint16_t)(hue % 360);
}

struct indicator_rgb indicator_effect_frame(const struct indicator_settings *settings,
					    uint32_t elapsed_ms, bool busy)
{
	uint16_t hue = busy ? 0 : settings->hue;
	uint8_t saturation = busy ? 100 : settings->saturation;
	uint8_t brightness = settings->brightness;

	switch (settings->effect) {
	case INDICATOR_EFFECT_BREATHE:
		brightness = indicator_scale_brightness(
			brightness, INDICATOR_BREATHE_MIN_PERCENT,
			indicator_triangle_wave(elapsed_ms, INDICATOR_BREATHE_PERIOD_MS));
		break;
	case INDICATOR_EFFECT_SPECTRUM:
		if (!busy) {
			hue = indicator_rotate_hue(hue, elapsed_ms, INDICATOR_SPECTRUM_PERIOD_MS);
		}
		break;
	case INDICATOR_EFFECT_SWIRL:
		if (!busy) {
			hue = indicator_rotate_hue(hue, elapsed_ms, INDICATOR_SWIRL_PERIOD_MS);
		}
		brightness = indicator_scale_brightness(
			brightness, INDICATOR_SWIRL_MIN_PERCENT,
			indicator_triangle_wave(elapsed_ms, INDICATOR_SWIRL_PULSE_PERIOD_MS));
		break;
	case INDICATOR_EFFECT_SOLID:
	default:
		break;
	}

	struct indicator_rgb color = hsb_to_rgb(hue, saturation);
	return BRI(color, brightness);
}
