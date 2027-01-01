/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <stddef.h>
#include <string.h>

#include <app/led_strip_remap_model.h>

static bool indicator_label_matches(const struct led_strip_remap_indicator *indicator,
				    const char *label)
{
	return indicator->label != NULL && strcmp(indicator->label, label) == 0;
}

enum led_strip_remap_validate_result
led_strip_remap_model_validate(uint32_t chain_length, uint32_t led_strip_len,
			       const uint32_t *map, uint32_t map_len,
			       const struct led_strip_remap_indicator *indicators,
			       uint32_t indicator_count,
			       struct led_strip_remap_validation_error *error)
{
	if (chain_length != led_strip_len) {
		return LED_STRIP_REMAP_VALIDATE_CHAIN_MISMATCH;
	}

	if (map_len != chain_length) {
		return LED_STRIP_REMAP_VALIDATE_MAP_LENGTH_MISMATCH;
	}

	if ((map_len > 0 && map == NULL) ||
	    (indicator_count > 0 && indicators == NULL)) {
		return LED_STRIP_REMAP_VALIDATE_INVALID_ARGUMENT;
	}

	for (uint32_t i = 0; i < indicator_count; i++) {
		if (indicators[i].led_cnt > 0 && indicators[i].led_indexes == NULL) {
			return LED_STRIP_REMAP_VALIDATE_INVALID_ARGUMENT;
		}
	}

	for (uint32_t i = 0; i < map_len; i++) {
		if (map[i] >= led_strip_len) {
			if (error != NULL) {
				error->index = i;
				error->value = map[i];
			}

			return LED_STRIP_REMAP_VALIDATE_MAP_INDEX_OUT_OF_RANGE;
		}
	}

	for (uint32_t i = 0; i < indicator_count; i++) {
		const struct led_strip_remap_indicator *indicator = &indicators[i];

		for (uint32_t j = 0; j < indicator->led_cnt; j++) {
			if (indicator->led_indexes[j] >= led_strip_len) {
				if (error != NULL) {
					error->index = i;
					error->value = indicator->led_indexes[j];
				}

				return LED_STRIP_REMAP_VALIDATE_INDICATOR_INDEX_OUT_OF_RANGE;
			}
		}
	}

	return LED_STRIP_REMAP_VALIDATE_OK;
}

void led_strip_remap_model_update(uint8_t *mapped, const uint8_t *input,
				  uint32_t input_count, const uint32_t *map,
				  uint32_t map_len, size_t pixel_size)
{
	const uint32_t count = input_count < map_len ? input_count : map_len;

	if (pixel_size == 0 || pixel_size > LED_STRIP_REMAP_MAX_PIXEL_SIZE || count == 0 ||
	    mapped == NULL || input == NULL || map == NULL) {
		return;
	}

	for (uint32_t i = 0; i < count; i++) {
		memcpy(mapped + (size_t)map[i] * pixel_size, input + (size_t)i * pixel_size,
		       pixel_size);
	}
}

void led_strip_remap_model_compose(uint8_t *output, uint32_t map_len, const uint8_t *mapped,
				   const struct led_strip_remap_indicator *indicators,
				   const struct led_strip_remap_indicator_state *states,
				   uint32_t indicator_count, size_t pixel_size)
{
	static const uint8_t off[LED_STRIP_REMAP_MAX_PIXEL_SIZE] = { 0 };

	if (output == NULL || pixel_size == 0 || pixel_size > LED_STRIP_REMAP_MAX_PIXEL_SIZE) {
		return;
	}

	if (map_len > 0 && mapped == NULL) {
		return;
	}

	if (indicator_count > 0 && (indicators == NULL || states == NULL)) {
		return;
	}

	for (uint32_t i = 0; i < indicator_count; i++) {
		if (indicators[i].led_cnt > 0 && indicators[i].led_indexes == NULL) {
			return;
		}
	}

	for (uint32_t i = 0; i < map_len; i++) {
		memcpy(output + (size_t)i * pixel_size, mapped + (size_t)i * pixel_size,
		       pixel_size);
	}

	for (uint32_t i = 0; i < indicator_count; i++) {
		const struct led_strip_remap_indicator *indicator = &indicators[i];
		const struct led_strip_remap_indicator_state *state = &states[i];
		const uint8_t *color = state->active ? state->color : off;

		for (uint32_t j = 0; j < indicator->led_cnt; j++) {
			const size_t offset = (size_t)indicator->led_indexes[j] * pixel_size;

			memcpy(output + offset, color, pixel_size);
		}
	}
}

uint32_t led_strip_remap_model_set(struct led_strip_remap_indicator_state *states,
				   const struct led_strip_remap_indicator *indicators,
				   uint32_t indicator_count, const char *label,
				   const uint8_t *color, size_t pixel_size)
{
	uint32_t updated = 0;

	if (states == NULL || indicators == NULL || label == NULL || color == NULL ||
	    pixel_size == 0 || pixel_size > LED_STRIP_REMAP_MAX_PIXEL_SIZE) {
		return 0;
	}

	for (uint32_t i = 0; i < indicator_count; i++) {
		if (!indicator_label_matches(&indicators[i], label)) {
			continue;
		}

		memset(states[i].color, 0, sizeof(states[i].color));
		memcpy(states[i].color, color, pixel_size);
		states[i].active = true;
		updated++;
	}

	return updated;
}

uint32_t led_strip_remap_model_clear(struct led_strip_remap_indicator_state *states,
				     const struct led_strip_remap_indicator *indicators,
				     uint32_t indicator_count, const char *label)
{
	uint32_t updated = 0;

	if (states == NULL || indicators == NULL || label == NULL) {
		return 0;
	}

	for (uint32_t i = 0; i < indicator_count; i++) {
		if (!indicator_label_matches(&indicators[i], label)) {
			continue;
		}

		states[i].active = false;
		updated++;
	}

	return updated;
}
