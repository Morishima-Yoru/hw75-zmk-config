/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Pixel bytes are opaque; allow an optional per-pixel scratch byte (Zephyr led_rgb). */
#define LED_STRIP_REMAP_MAX_PIXEL_SIZE 4U

struct led_strip_remap_indicator {
	const char *label;
	const uint32_t *led_indexes;
	uint32_t led_cnt;
};

struct led_strip_remap_indicator_state {
	bool active;
	uint8_t color[LED_STRIP_REMAP_MAX_PIXEL_SIZE];
};

struct led_strip_remap_validation_error {
	uint32_t index; /* map position for map errors, indicator index for indicator errors */
	uint32_t value; /* offending LED index */
};

enum led_strip_remap_validate_result {
	LED_STRIP_REMAP_VALIDATE_OK = 0,
	LED_STRIP_REMAP_VALIDATE_CHAIN_MISMATCH,
	LED_STRIP_REMAP_VALIDATE_MAP_LENGTH_MISMATCH,
	LED_STRIP_REMAP_VALIDATE_MAP_INDEX_OUT_OF_RANGE,
	LED_STRIP_REMAP_VALIDATE_INDICATOR_INDEX_OUT_OF_RANGE,
	LED_STRIP_REMAP_VALIDATE_INVALID_ARGUMENT,
};

/*
 * Validate a remap configuration in driver order: chain length, map length,
 * NULL pointers, map index range, then indicator index range.
 * On success (and for non-index failures) *error is left untouched. On index
 * range failures *error receives the offending position and LED index; a NULL
 * error pointer is accepted and the details are ignored.
 */
enum led_strip_remap_validate_result
led_strip_remap_model_validate(uint32_t chain_length, uint32_t led_strip_len,
			       const uint32_t *map, uint32_t map_len,
			       const struct led_strip_remap_indicator *indicators,
			       uint32_t indicator_count,
			       struct led_strip_remap_validation_error *error);

/*
 * Copy up to map_len input pixels (pixel_size opaque bytes each) into mapped at
 * their remapped positions; untouched mapped pixels stay as-is. No-op when
 * pixel_size is 0 or exceeds MAX, mapped/input/map is NULL, or the clamped
 * pixel count is zero.
 */
void led_strip_remap_model_update(uint8_t *mapped, const uint8_t *input,
				  uint32_t input_count, const uint32_t *map,
				  uint32_t map_len, size_t pixel_size);

/*
 * Compose the output frame: copy map_len mapped pixels, then overlay each
 * indicator in order, writing its active color or off (pixel_size zero bytes)
 * when inactive at every indicator index. Later indicators overwrite earlier
 * ones. No-op for invalid pixel_size or unless all pointers required for
 * nonzero work are non-NULL.
 */
void led_strip_remap_model_compose(uint8_t *output, uint32_t map_len, const uint8_t *mapped,
				   const struct led_strip_remap_indicator *indicators,
				   const struct led_strip_remap_indicator_state *states,
				   uint32_t indicator_count, size_t pixel_size);

/*
 * Set color (pixel_size opaque bytes, remaining state bytes zeroed) and active
 * state for every indicator whose label matches label. Returns the number of
 * matching indicators updated; NULL/invalid arguments return 0 without changes.
 */
uint32_t led_strip_remap_model_set(struct led_strip_remap_indicator_state *states,
				   const struct led_strip_remap_indicator *indicators,
				   uint32_t indicator_count, const char *label,
				   const uint8_t *color, size_t pixel_size);

/*
 * Clear the active state (preserving color) for every indicator whose label
 * matches label. Returns the number of matching indicators updated; NULL
 * arguments return 0 without changing any state.
 */
uint32_t led_strip_remap_model_clear(struct led_strip_remap_indicator_state *states,
				     const struct led_strip_remap_indicator *indicators,
				     uint32_t indicator_count, const char *label);
