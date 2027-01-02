/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <app/led_strip_remap_model.h>

#include "test.h"

#define TEST_PIXEL_SIZE 3U

static void test_constants_and_struct_shape(void)
{
	const uint32_t indexes[] = { 1, 3 };
	const struct led_strip_remap_indicator indicator = {
		.label = "test",
		.led_indexes = indexes,
		.led_cnt = 2,
	};
	const uint8_t color[] = { 0x11, 0x22, 0x33 };
	struct led_strip_remap_indicator_state state = { 0 };
	struct led_strip_remap_validation_error error = { 0 };
	const struct led_strip_remap_indicator_state sentinel = state;

	CHECK_EQ(TEST_PIXEL_SIZE, 3);
	CHECK_EQ(LED_STRIP_REMAP_MAX_PIXEL_SIZE, 4);
	CHECK_EQ(sizeof(state.color), LED_STRIP_REMAP_MAX_PIXEL_SIZE);
	CHECK_EQ(sizeof(((struct led_strip_remap_indicator_state *)0)->color),
		 LED_STRIP_REMAP_MAX_PIXEL_SIZE);

	CHECK_STR_EQ(indicator.label, "test");
	CHECK_EQ(indicator.led_indexes[0], 1);
	CHECK_EQ(indicator.led_indexes[1], 3);
	CHECK_EQ(indicator.led_cnt, 2);

	state.active = true;
	memcpy(state.color, color, sizeof(color));
	CHECK_EQ(state.active, true);
	CHECK_EQ(memcmp(state.color, color, sizeof(color)), 0);
	CHECK_EQ(sentinel.active, false);

	error.index = 4;
	error.value = 9;
	CHECK_EQ(error.index, 4);
	CHECK_EQ(error.value, 9);
}

static void test_validation_result_values(void)
{
	CHECK_EQ(LED_STRIP_REMAP_VALIDATE_OK, 0);
	CHECK(LED_STRIP_REMAP_VALIDATE_CHAIN_MISMATCH != LED_STRIP_REMAP_VALIDATE_OK);
	CHECK(LED_STRIP_REMAP_VALIDATE_MAP_LENGTH_MISMATCH !=
	      LED_STRIP_REMAP_VALIDATE_CHAIN_MISMATCH);
	CHECK(LED_STRIP_REMAP_VALIDATE_MAP_INDEX_OUT_OF_RANGE !=
	      LED_STRIP_REMAP_VALIDATE_MAP_LENGTH_MISMATCH);
	CHECK(LED_STRIP_REMAP_VALIDATE_INDICATOR_INDEX_OUT_OF_RANGE !=
	      LED_STRIP_REMAP_VALIDATE_MAP_INDEX_OUT_OF_RANGE);
	CHECK(LED_STRIP_REMAP_VALIDATE_INVALID_ARGUMENT !=
	      LED_STRIP_REMAP_VALIDATE_INDICATOR_INDEX_OUT_OF_RANGE);
}

static void test_validate_chain_mismatch(void)
{
	const uint32_t map[] = { 0, 1, 2, 3 };
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 1 },
	};
	struct led_strip_remap_validation_error error = { .index = 0x1111, .value = 0x2222 };
	const struct led_strip_remap_validation_error sentinel = error;

	CHECK_EQ(led_strip_remap_model_validate(4, 5, map, 4, indicators, 1, &error),
		 LED_STRIP_REMAP_VALIDATE_CHAIN_MISMATCH);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Chain mismatch is reported before map length mismatch. */
	CHECK_EQ(led_strip_remap_model_validate(4, 5, map, 7, indicators, 1, &error),
		 LED_STRIP_REMAP_VALIDATE_CHAIN_MISMATCH);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Chain mismatch is reported before NULL pointer checks. */
	CHECK_EQ(led_strip_remap_model_validate(4, 5, NULL, 4, NULL, 1, &error),
		 LED_STRIP_REMAP_VALIDATE_CHAIN_MISMATCH);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Chain mismatch with NULL error pointer. */
	CHECK_EQ(led_strip_remap_model_validate(6, 7, NULL, 0, NULL, 0, NULL),
		 LED_STRIP_REMAP_VALIDATE_CHAIN_MISMATCH);
}

static void test_validate_map_length_mismatch(void)
{
	const uint32_t map[] = { 0, 1, 2 };
	struct led_strip_remap_validation_error error = { .index = 0x1111, .value = 0x2222 };
	const struct led_strip_remap_validation_error sentinel = error;

	CHECK_EQ(led_strip_remap_model_validate(4, 4, map, 3, NULL, 0, &error),
		 LED_STRIP_REMAP_VALIDATE_MAP_LENGTH_MISMATCH);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Map length mismatch is reported before NULL map pointer. */
	CHECK_EQ(led_strip_remap_model_validate(4, 4, NULL, 3, NULL, 0, &error),
		 LED_STRIP_REMAP_VALIDATE_MAP_LENGTH_MISMATCH);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Longer map than chain length also mismatches. */
	CHECK_EQ(led_strip_remap_model_validate(2, 2, map, 3, NULL, 0, &error),
		 LED_STRIP_REMAP_VALIDATE_MAP_LENGTH_MISMATCH);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Null error pointer. */
	CHECK_EQ(led_strip_remap_model_validate(4, 4, map, 3, NULL, 0, NULL),
		 LED_STRIP_REMAP_VALIDATE_MAP_LENGTH_MISMATCH);
}

static void test_validate_invalid_arguments(void)
{
	const uint32_t map[] = { 0, 1 };
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator valid_indicator = {
		.label = "a",
		.led_indexes = indexes,
		.led_cnt = 1,
	};
	const struct led_strip_remap_indicator null_indexes_indicator = {
		.label = "b",
		.led_indexes = NULL,
		.led_cnt = 1,
	};
	const struct led_strip_remap_indicator indicators_ok[] = { valid_indicator };
	const struct led_strip_remap_indicator indicators_null_entry[] = {
		valid_indicator,
		null_indexes_indicator,
	};
	const uint32_t bad_map[] = { 0, 2 };
	struct led_strip_remap_validation_error error = { .index = 0x1111, .value = 0x2222 };
	const struct led_strip_remap_validation_error sentinel = error;

	/* map_len > 0 with NULL map. */
	CHECK_EQ(led_strip_remap_model_validate(2, 2, NULL, 2, indicators_ok, 1, &error),
		 LED_STRIP_REMAP_VALIDATE_INVALID_ARGUMENT);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* indicator_count > 0 with NULL indicators. */
	CHECK_EQ(led_strip_remap_model_validate(2, 2, map, 2, NULL, 1, &error),
		 LED_STRIP_REMAP_VALIDATE_INVALID_ARGUMENT);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Indicator with led_cnt > 0 and NULL led_indexes. */
	CHECK_EQ(led_strip_remap_model_validate(2, 2, map, 2, indicators_null_entry, 2,
						&error),
		 LED_STRIP_REMAP_VALIDATE_INVALID_ARGUMENT);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Invalid argument is reported before map index out of range. */
	CHECK_EQ(led_strip_remap_model_validate(2, 2, bad_map, 2, indicators_null_entry, 2,
						&error),
		 LED_STRIP_REMAP_VALIDATE_INVALID_ARGUMENT);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Indicator with led_cnt > 0 and NULL led_indexes, valid map. */
	CHECK_EQ(led_strip_remap_model_validate(2, 2, map, 2, &null_indexes_indicator, 1,
						&error),
		 LED_STRIP_REMAP_VALIDATE_INVALID_ARGUMENT);

	/* NULL error pointer is accepted for invalid arguments. */
	CHECK_EQ(led_strip_remap_model_validate(2, 2, NULL, 2, NULL, 1, NULL),
		 LED_STRIP_REMAP_VALIDATE_INVALID_ARGUMENT);
}

static void test_validate_map_index_out_of_range(void)
{
	const uint32_t map[] = { 3, 0, 4, 9 };
	struct led_strip_remap_validation_error error = { .index = 0x1111, .value = 0x2222 };

	CHECK_EQ(led_strip_remap_model_validate(4, 4, map, 4, NULL, 0, &error),
		 LED_STRIP_REMAP_VALIDATE_MAP_INDEX_OUT_OF_RANGE);
	CHECK_EQ(error.index, 2);
	CHECK_EQ(error.value, 4);

	/* Index equal to led_strip_len is out of range. */
	const uint32_t boundary_map[] = { 0, 1, 2, 4 };

	CHECK_EQ(led_strip_remap_model_validate(4, 4, boundary_map, 4, NULL, 0, &error),
		 LED_STRIP_REMAP_VALIDATE_MAP_INDEX_OUT_OF_RANGE);
	CHECK_EQ(error.index, 3);
	CHECK_EQ(error.value, 4);

	/* NULL error pointer is accepted and details ignored. */
	CHECK_EQ(led_strip_remap_model_validate(4, 4, map, 4, NULL, 0, NULL),
		 LED_STRIP_REMAP_VALIDATE_MAP_INDEX_OUT_OF_RANGE);
}

static void test_validate_indicator_index_out_of_range(void)
{
	const uint32_t map[] = { 0, 1, 2, 3 };
	const uint32_t indexes0[] = { 0, 3 };
	const uint32_t indexes1[] = { 1, 4, 8 };
	const uint32_t indexes2[] = { 2 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "first", .led_indexes = indexes0, .led_cnt = 2 },
		{ .label = "second", .led_indexes = indexes1, .led_cnt = 3 },
		{ .label = "third", .led_indexes = indexes2, .led_cnt = 1 },
	};
	struct led_strip_remap_validation_error error = { .index = 0x1111, .value = 0x2222 };

	CHECK_EQ(led_strip_remap_model_validate(4, 4, map, 4, indicators, 3, &error),
		 LED_STRIP_REMAP_VALIDATE_INDICATOR_INDEX_OUT_OF_RANGE);
	CHECK_EQ(error.index, 1);
	CHECK_EQ(error.value, 4);

	/* Earlier indicator wins over later indicator. */
	const uint32_t indexes_early[] = { 0, 9 };
	const uint32_t indexes_late[] = { 5 };
	const struct led_strip_remap_indicator indicators_order[] = {
		{ .label = "early", .led_indexes = indexes_early, .led_cnt = 2 },
		{ .label = "late", .led_indexes = indexes_late, .led_cnt = 1 },
	};

	CHECK_EQ(led_strip_remap_model_validate(4, 4, map, 4, indicators_order, 2, &error),
		 LED_STRIP_REMAP_VALIDATE_INDICATOR_INDEX_OUT_OF_RANGE);
	CHECK_EQ(error.index, 0);
	CHECK_EQ(error.value, 9);

	/* Index equal to led_strip_len is out of range. */
	const uint32_t indexes_boundary[] = { 0, 4 };
	const struct led_strip_remap_indicator indicators_boundary[] = {
		{ .label = "boundary", .led_indexes = indexes_boundary, .led_cnt = 2 },
	};

	CHECK_EQ(led_strip_remap_model_validate(4, 4, map, 4, indicators_boundary, 1, &error),
		 LED_STRIP_REMAP_VALIDATE_INDICATOR_INDEX_OUT_OF_RANGE);
	CHECK_EQ(error.index, 0);
	CHECK_EQ(error.value, 4);

	/* NULL error pointer is accepted and details ignored. */
	CHECK_EQ(led_strip_remap_model_validate(4, 4, map, 4, indicators, 3, NULL),
		 LED_STRIP_REMAP_VALIDATE_INDICATOR_INDEX_OUT_OF_RANGE);
}

static void test_validate_map_checked_before_indicators(void)
{
	const uint32_t map[] = { 0, 5 };
	const uint32_t indexes[] = { 0, 6 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 2 },
	};
	struct led_strip_remap_validation_error error = { .index = 0x1111, .value = 0x2222 };

	CHECK_EQ(led_strip_remap_model_validate(2, 2, map, 2, indicators, 1, &error),
		 LED_STRIP_REMAP_VALIDATE_MAP_INDEX_OUT_OF_RANGE);
	CHECK_EQ(error.index, 1);
	CHECK_EQ(error.value, 5);
}

static void test_validate_valid_configurations(void)
{
	const uint32_t map[] = { 2, 0, 3, 1 };
	const uint32_t indexes[] = { 0, 3 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 2 },
		{ .label = "empty", .led_indexes = NULL, .led_cnt = 0 },
	};
	const struct led_strip_remap_indicator empty_indicators[] = {
		{ .label = "zero", .led_indexes = NULL, .led_cnt = 0 },
	};
	struct led_strip_remap_validation_error error = { .index = 0x1111, .value = 0x2222 };
	const struct led_strip_remap_validation_error sentinel = error;

	CHECK_EQ(led_strip_remap_model_validate(4, 4, map, 4, indicators, 2, &error),
		 LED_STRIP_REMAP_VALIDATE_OK);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Empty configuration. */
	CHECK_EQ(led_strip_remap_model_validate(0, 0, NULL, 0, NULL, 0, &error),
		 LED_STRIP_REMAP_VALIDATE_OK);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Zero-length map with indicators that have no LED indexes. */
	CHECK_EQ(led_strip_remap_model_validate(0, 0, NULL, 0, empty_indicators, 1, &error),
		 LED_STRIP_REMAP_VALIDATE_OK);
	CHECK_EQ(memcmp(&error, &sentinel, sizeof(error)), 0);

	/* Empty configuration with NULL error pointer. */
	CHECK_EQ(led_strip_remap_model_validate(0, 0, NULL, 0, NULL, 0, NULL),
		 LED_STRIP_REMAP_VALIDATE_OK);

	/* Single-pixel chain boundary. */
	const uint32_t single_map[] = { 0 };
	const uint32_t single_indexes[] = { 0 };
	const struct led_strip_remap_indicator single_indicators[] = {
		{ .label = "single", .led_indexes = single_indexes, .led_cnt = 1 },
	};

	CHECK_EQ(led_strip_remap_model_validate(1, 1, single_map, 1, single_indicators, 1,
						&error),
		 LED_STRIP_REMAP_VALIDATE_OK);
}

static void test_update_remap_order(void)
{
	const uint8_t input[] = {
		1,  2,  3,  /* input pixel 0 */
		4,  5,  6,  /* input pixel 1 */
		7,  8,  9,  /* input pixel 2 */
	};
	const uint32_t map[] = { 2, 0, 1 };
	const uint8_t expected[] = {
		4,  5,  6,  /* mapped pixel 0 = input pixel 1 */
		7,  8,  9,  /* mapped pixel 1 = input pixel 2 */
		1,  2,  3,  /* mapped pixel 2 = input pixel 0 */
	};
	uint8_t mapped[sizeof(expected)];

	memset(mapped, 0xAA, sizeof(mapped));
	led_strip_remap_model_update(mapped, input, 3, map, 3, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(mapped, expected, sizeof(expected)), 0);
}

static void test_update_leaves_unmapped_entries_untouched(void)
{
	const uint8_t input[] = { 1, 2, 3, 4, 5, 6 };
	const uint32_t map[] = { 3, 1 };
	const uint8_t expected[] = {
		0xAA, 0xAA, 0xAA, /* mapped pixel 0 untouched */
		4,    5,    6,    /* mapped pixel 1 = input pixel 1 */
		0xAA, 0xAA, 0xAA, /* mapped pixel 2 untouched */
		1,    2,    3,    /* mapped pixel 3 = input pixel 0 */
	};

	uint8_t mapped[sizeof(expected)];

	memset(mapped, 0xAA, sizeof(mapped));
	led_strip_remap_model_update(mapped, input, 2, map, 2, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(mapped, expected, sizeof(expected)), 0);
}

static void test_update_clamps_input_count(void)
{
	const uint8_t input[] = {
		1,  2,  3,  /* input pixel 0 */
		4,  5,  6,  /* input pixel 1 */
		7,  8,  9,  /* input pixel 2 */
		10, 11, 12, /* input pixel 3 */
	};
	const uint32_t map[] = { 2, 0 };
	const uint8_t expected[] = {
		4,    5,    6,    /* mapped pixel 0 = input pixel 1 */
		0xAA, 0xAA, 0xAA, /* mapped pixel 1 untouched */
		1,    2,    3,    /* mapped pixel 2 = input pixel 0 */
	};
	uint8_t mapped[sizeof(expected)];

	memset(mapped, 0xAA, sizeof(mapped));
	led_strip_remap_model_update(mapped, input, 4, map, 2, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(mapped, expected, sizeof(expected)), 0);
}

static void test_update_zero_count_noop(void)
{
	const uint8_t input[] = { 1, 2, 3 };
	const uint32_t map[] = { 0 };
	const uint8_t expected[] = { 0xAA, 0xAA, 0xAA };
	uint8_t mapped[sizeof(expected)];

	memset(mapped, 0xAA, sizeof(mapped));
	led_strip_remap_model_update(mapped, input, 0, map, 1, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(mapped, expected, sizeof(expected)), 0);

	/* map_len zero is also a no-op even with nonzero input_count. */
	led_strip_remap_model_update(mapped, input, 1, map, 0, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(mapped, expected, sizeof(expected)), 0);
}

static void test_update_null_arguments_noop(void)
{
	const uint8_t input[] = { 1, 2, 3 };
	const uint32_t map[] = { 0 };
	const uint8_t expected[] = { 0xAA, 0xAA, 0xAA };
	uint8_t mapped[sizeof(expected)];

	memset(mapped, 0xAA, sizeof(mapped));
	led_strip_remap_model_update(NULL, input, 1, map, 1, TEST_PIXEL_SIZE);
	led_strip_remap_model_update(mapped, NULL, 1, map, 1, TEST_PIXEL_SIZE);
	led_strip_remap_model_update(mapped, input, 1, NULL, 1, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(mapped, expected, sizeof(expected)), 0);

	/* NULL pointers with zero work are accepted. */
	led_strip_remap_model_update(NULL, NULL, 0, NULL, 0, TEST_PIXEL_SIZE);
	led_strip_remap_model_update(mapped, NULL, 0, NULL, 0, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(mapped, expected, sizeof(expected)), 0);
}

static void test_compose_copies_mapped_pixels(void)
{
	const uint8_t mapped[] = {
		1, 2, 3, /* pixel 0 */
		4, 5, 6, /* pixel 1 */
		7, 8, 9, /* pixel 2 */
	};
	uint8_t output[sizeof(mapped) + 2];

	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 3, mapped, NULL, NULL, 0, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, mapped, sizeof(mapped)), 0);
	CHECK_EQ(output[sizeof(mapped)], 0xAA);
	CHECK_EQ(output[sizeof(mapped) + 1], 0xAA);
}

static void test_compose_active_indicator_overwrites(void)
{
	const uint8_t mapped[] = {
		1,  2,  3,  /* pixel 0 */
		4,  5,  6,  /* pixel 1 */
		7,  8,  9,  /* pixel 2 */
		10, 11, 12, /* pixel 3 */
	};
	const uint32_t indexes[] = { 1, 3 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 2 },
	};
	const struct led_strip_remap_indicator_state states[] = {
		{ .active = true, .color = { 0xA1, 0xA2, 0xA3 } },
	};
	const uint8_t expected[] = {
		1,    2,    3,    /* pixel 0 from mapped */
		0xA1, 0xA2, 0xA3, /* pixel 1 from indicator */
		7,    8,    9,    /* pixel 2 from mapped */
		0xA1, 0xA2, 0xA3, /* pixel 3 from indicator */
	};
	uint8_t output[sizeof(expected) + 1];

	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 4, mapped, indicators, states, 1, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected, sizeof(expected)), 0);
	CHECK_EQ(output[sizeof(expected)], 0xAA);
}

static void test_compose_inactive_indicator_writes_off(void)
{
	const uint8_t mapped[] = {
		1, 2, 3, /* pixel 0 */
		4, 5, 6, /* pixel 1 */
		7, 8, 9, /* pixel 2 */
	};
	const uint32_t indexes[] = { 0, 2 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 2 },
	};
	/* Inactive indicator ignores its color and writes zero bytes. */
	const struct led_strip_remap_indicator_state states[] = {
		{ .active = false, .color = { 0xFF, 0xEE, 0xDD } },
	};
	const uint8_t expected[] = {
		0, 0, 0, /* pixel 0 cleared */
		4, 5, 6, /* pixel 1 from mapped */
		0, 0, 0, /* pixel 2 cleared */
	};
	uint8_t output[sizeof(expected)];

	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 3, mapped, indicators, states, 1, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected, sizeof(expected)), 0);
}

static void test_compose_multiple_indicators_overlap_order(void)
{
	const uint8_t mapped[] = {
		1,  2,  3,  /* pixel 0 */
		4,  5,  6,  /* pixel 1 */
		7,  8,  9,  /* pixel 2 */
		10, 11, 12, /* pixel 3 */
	};
	const uint32_t indexes0[] = { 0, 2 };
	const uint32_t indexes1[] = { 2, 3 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes0, .led_cnt = 2 },
		{ .label = "b", .led_indexes = indexes1, .led_cnt = 2 },
	};
	const struct led_strip_remap_indicator_state states[] = {
		{ .active = true, .color = { 0x11, 0x12, 0x13 } },
		{ .active = true, .color = { 0x21, 0x22, 0x23 } },
	};
	const uint8_t expected[] = {
		0x11, 0x12, 0x13, /* pixel 0 from indicator a */
		4,    5,    6,    /* pixel 1 from mapped */
		0x21, 0x22, 0x23, /* pixel 2 overwritten by later indicator b */
		0x21, 0x22, 0x23, /* pixel 3 from indicator b */
	};
	uint8_t output[sizeof(expected)];

	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 4, mapped, indicators, states, 2, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected, sizeof(expected)), 0);

	/* A later inactive indicator blanks an earlier active indicator's pixel. */
	const struct led_strip_remap_indicator_state states_off[] = {
		{ .active = true, .color = { 0x11, 0x12, 0x13 } },
		{ .active = false, .color = { 0x21, 0x22, 0x23 } },
	};
	const uint8_t expected_off[] = {
		0x11, 0x12, 0x13, /* pixel 0 from indicator a */
		4,    5,    6,    /* pixel 1 from mapped */
		0,    0,    0,    /* pixel 2 blanked by later indicator b */
		0,    0,    0,    /* pixel 3 blanked by indicator b */
	};

	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 4, mapped, indicators, states_off, 2,
				      TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected_off, sizeof(expected_off)), 0);
}

static void test_compose_zero_index_indicator(void)
{
	const uint8_t mapped[] = {
		1, 2, 3, /* pixel 0 */
		4, 5, 6, /* pixel 1 */
	};
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "zero", .led_indexes = indexes, .led_cnt = 1 },
	};
	const struct led_strip_remap_indicator_state states[] = {
		{ .active = true, .color = { 0x31, 0x32, 0x33 } },
	};
	const uint8_t expected[] = {
		0x31, 0x32, 0x33, /* pixel 0 from indicator at index 0 */
		4,    5,    6,    /* pixel 1 from mapped */
	};
	uint8_t output[sizeof(expected)];

	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 2, mapped, indicators, states, 1, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected, sizeof(expected)), 0);
}

static void test_compose_indicator_with_no_indexes(void)
{
	const uint8_t mapped[] = { 1, 2, 3, 4, 5, 6 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "empty", .led_indexes = NULL, .led_cnt = 0 },
	};
	const struct led_strip_remap_indicator_state states[] = {
		{ .active = true, .color = { 0xFF, 0xEE, 0xDD } },
	};
	uint8_t output[sizeof(mapped)];

	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 2, mapped, indicators, states, 1, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, mapped, sizeof(mapped)), 0);
}

static void test_compose_null_arguments_noop(void)
{
	const uint8_t mapped[] = { 1, 2, 3, 4, 5, 6 };
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 1 },
	};
	const struct led_strip_remap_indicator_state states[] = {
		{ .active = true, .color = { 9, 8, 7 } },
	};
	const struct led_strip_remap_indicator null_indexes_indicators[] = {
		{ .label = "null", .led_indexes = NULL, .led_cnt = 1 },
	};
	uint8_t output[sizeof(mapped)];
	uint8_t expected[sizeof(mapped)];

	memset(expected, 0xAA, sizeof(expected));

	/* NULL output is a no-op. */
	led_strip_remap_model_compose(NULL, 2, mapped, indicators, states, 1, TEST_PIXEL_SIZE);

	/* NULL mapped is a no-op when map_len > 0. */
	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 2, NULL, indicators, states, 1, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected, sizeof(expected)), 0);

	/* NULL indicators is a no-op when indicator_count > 0. */
	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 2, mapped, NULL, states, 1, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected, sizeof(expected)), 0);

	/* NULL states is a no-op when indicator_count > 0. */
	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 2, mapped, indicators, NULL, 1, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected, sizeof(expected)), 0);

	/* Indicator with led_cnt > 0 and NULL led_indexes is a no-op. */
	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 2, mapped, null_indexes_indicators, states, 1,
				      TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected, sizeof(expected)), 0);

	/* NULL pointers with zero work are accepted and leave output untouched. */
	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 0, NULL, NULL, NULL, 0, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected, sizeof(expected)), 0);
	led_strip_remap_model_compose(NULL, 0, NULL, NULL, NULL, 0, TEST_PIXEL_SIZE);
}

static void test_set_updates_all_duplicates(void)
{
	const uint32_t indexes0[] = { 0 };
	const uint32_t indexes1[] = { 1 };
	const uint32_t indexes2[] = { 2 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "dup", .led_indexes = indexes0, .led_cnt = 1 },
		{ .label = "other", .led_indexes = indexes1, .led_cnt = 1 },
		{ .label = "dup", .led_indexes = indexes2, .led_cnt = 1 },
	};
	struct led_strip_remap_indicator_state states[3] = { 0 };
	const uint8_t color[] = { 0x10, 0x20, 0x30 };

	CHECK_EQ(led_strip_remap_model_set(states, indicators, 3, "dup", color, TEST_PIXEL_SIZE),
		 2);
	CHECK_EQ(states[0].active, true);
	CHECK_EQ(memcmp(states[0].color, color, sizeof(color)), 0);
	CHECK_EQ(states[1].active, false);
	CHECK_EQ(states[1].color[0], 0);
	CHECK_EQ(states[1].color[1], 0);
	CHECK_EQ(states[1].color[2], 0);
	CHECK_EQ(states[2].active, true);
	CHECK_EQ(memcmp(states[2].color, color, sizeof(color)), 0);
}

static void test_set_changes_color_and_active(void)
{
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 1 },
	};
	struct led_strip_remap_indicator_state states[1] = {
		{ .active = false, .color = { 0xAA, 0xBB, 0xCC } },
	};
	const uint8_t color1[] = { 0x01, 0x02, 0x03 };
	const uint8_t color2[] = { 0x04, 0x05, 0x06 };

	CHECK_EQ(led_strip_remap_model_set(states, indicators, 1, "a", color1, TEST_PIXEL_SIZE), 1);
	CHECK_EQ(states[0].active, true);
	CHECK_EQ(memcmp(states[0].color, color1, sizeof(color1)), 0);

	/* Setting again overwrites the stored color. */
	CHECK_EQ(led_strip_remap_model_set(states, indicators, 1, "a", color2, TEST_PIXEL_SIZE), 1);
	CHECK_EQ(states[0].active, true);
	CHECK_EQ(memcmp(states[0].color, color2, sizeof(color2)), 0);
}

static void test_set_nonmatch_returns_zero(void)
{
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 1 },
	};
	const uint8_t initial_color[] = { 0xAA, 0xBB, 0xCC };
	struct led_strip_remap_indicator_state states[1] = {
		{ .active = true, .color = { 0xAA, 0xBB, 0xCC } },
	};
	const uint8_t color[] = { 0x01, 0x02, 0x03 };

	CHECK_EQ(led_strip_remap_model_set(states, indicators, 1, "missing", color,
					   TEST_PIXEL_SIZE),
		 0);
	CHECK_EQ(states[0].active, true);
	CHECK_EQ(memcmp(states[0].color, initial_color, sizeof(initial_color)), 0);
}

static void test_set_null_arguments_noop(void)
{
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 1 },
	};
	const uint8_t initial_color[] = { 0xAA, 0xBB, 0xCC };
	struct led_strip_remap_indicator_state states[1] = {
		{ .active = true, .color = { 0xAA, 0xBB, 0xCC } },
	};
	const uint8_t color[] = { 0x01, 0x02, 0x03 };

	CHECK_EQ(led_strip_remap_model_set(NULL, indicators, 1, "a", color, TEST_PIXEL_SIZE), 0);
	CHECK_EQ(led_strip_remap_model_set(states, NULL, 1, "a", color, TEST_PIXEL_SIZE), 0);
	CHECK_EQ(led_strip_remap_model_set(states, indicators, 1, NULL, color, TEST_PIXEL_SIZE), 0);
	CHECK_EQ(led_strip_remap_model_set(states, indicators, 1, "a", NULL, TEST_PIXEL_SIZE), 0);
	CHECK_EQ(states[0].active, true);
	CHECK_EQ(memcmp(states[0].color, initial_color, sizeof(initial_color)), 0);
}

static void test_set_skips_null_indicator_label(void)
{
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = NULL, .led_indexes = indexes, .led_cnt = 1 },
	};
	const uint8_t initial_color[] = { 0xAA, 0xBB, 0xCC };
	struct led_strip_remap_indicator_state states[1] = {
		{ .active = true, .color = { 0xAA, 0xBB, 0xCC } },
	};
	const uint8_t color[] = { 0x01, 0x02, 0x03 };

	CHECK_EQ(led_strip_remap_model_set(states, indicators, 1, "a", color, TEST_PIXEL_SIZE), 0);
	CHECK_EQ(states[0].active, true);
	CHECK_EQ(memcmp(states[0].color, initial_color, sizeof(initial_color)), 0);
}

static void test_clear_deactivates_and_preserves_color(void)
{
	const uint32_t indexes0[] = { 0 };
	const uint32_t indexes1[] = { 1 };
	const uint32_t indexes2[] = { 2 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "dup", .led_indexes = indexes0, .led_cnt = 1 },
		{ .label = "other", .led_indexes = indexes1, .led_cnt = 1 },
		{ .label = "dup", .led_indexes = indexes2, .led_cnt = 1 },
	};
	const uint8_t color0[] = { 0x10, 0x11, 0x12 };
	const uint8_t color1[] = { 0x20, 0x21, 0x22 };
	const uint8_t color2[] = { 0x30, 0x31, 0x32 };
	struct led_strip_remap_indicator_state states[3] = {
		{ .active = true, .color = { 0x10, 0x11, 0x12 } },
		{ .active = true, .color = { 0x20, 0x21, 0x22 } },
		{ .active = true, .color = { 0x30, 0x31, 0x32 } },
	};

	CHECK_EQ(led_strip_remap_model_clear(states, indicators, 3, "dup"), 2);
	CHECK_EQ(states[0].active, false);
	CHECK_EQ(memcmp(states[0].color, color0, sizeof(color0)), 0);
	CHECK_EQ(states[1].active, true);
	CHECK_EQ(memcmp(states[1].color, color1, sizeof(color1)), 0);
	CHECK_EQ(states[2].active, false);
	CHECK_EQ(memcmp(states[2].color, color2, sizeof(color2)), 0);
}

static void test_clear_nonmatch_and_already_inactive(void)
{
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 1 },
	};
	const uint8_t color[] = { 0xAA, 0xBB, 0xCC };
	struct led_strip_remap_indicator_state states[1] = {
		{ .active = false, .color = { 0xAA, 0xBB, 0xCC } },
	};

	/* Non-matching label returns 0 and leaves state unchanged. */
	CHECK_EQ(led_strip_remap_model_clear(states, indicators, 1, "missing"), 0);
	CHECK_EQ(states[0].active, false);
	CHECK_EQ(memcmp(states[0].color, color, sizeof(color)), 0);

	/* Matching an already inactive indicator still reports the match. */
	CHECK_EQ(led_strip_remap_model_clear(states, indicators, 1, "a"), 1);
	CHECK_EQ(states[0].active, false);
	CHECK_EQ(memcmp(states[0].color, color, sizeof(color)), 0);
}

static void test_clear_null_arguments_noop(void)
{
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 1 },
	};
	const uint8_t initial_color[] = { 0xAA, 0xBB, 0xCC };
	struct led_strip_remap_indicator_state states[1] = {
		{ .active = true, .color = { 0xAA, 0xBB, 0xCC } },
	};

	CHECK_EQ(led_strip_remap_model_clear(NULL, indicators, 1, "a"), 0);
	CHECK_EQ(led_strip_remap_model_clear(states, NULL, 1, "a"), 0);
	CHECK_EQ(led_strip_remap_model_clear(states, indicators, 1, NULL), 0);
	CHECK_EQ(states[0].active, true);
	CHECK_EQ(memcmp(states[0].color, initial_color, sizeof(initial_color)), 0);
}

static void test_clear_skips_null_indicator_label(void)
{
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = NULL, .led_indexes = indexes, .led_cnt = 1 },
	};
	struct led_strip_remap_indicator_state states[1] = {
		{ .active = true, .color = { 0xAA, 0xBB, 0xCC } },
	};

	CHECK_EQ(led_strip_remap_model_clear(states, indicators, 1, "a"), 0);
	CHECK_EQ(states[0].active, true);
}

static void test_set_and_clear_composition(void)
{
	const uint8_t mapped[] = {
		1,  2,  3,  /* pixel 0 */
		4,  5,  6,  /* pixel 1 */
		7,  8,  9,  /* pixel 2 */
		10, 11, 12, /* pixel 3 */
	};
	const uint32_t indexes0[] = { 0, 2 };
	const uint32_t indexes1[] = { 2, 3 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes0, .led_cnt = 2 },
		{ .label = "b", .led_indexes = indexes1, .led_cnt = 2 },
	};
	struct led_strip_remap_indicator_state states[2] = { 0 };
	const uint8_t color_a[] = { 0xA1, 0xA2, 0xA3 };
	const uint8_t color_b[] = { 0xB1, 0xB2, 0xB3 };
	uint8_t output[sizeof(mapped)];

	CHECK_EQ(led_strip_remap_model_set(states, indicators, 2, "a", color_a, TEST_PIXEL_SIZE),
		 1);
	CHECK_EQ(led_strip_remap_model_set(states, indicators, 2, "b", color_b, TEST_PIXEL_SIZE),
		 1);

	const uint8_t expected_both[] = {
		0xA1, 0xA2, 0xA3, /* pixel 0 from indicator a */
		4,    5,    6,    /* pixel 1 from mapped */
		0xB1, 0xB2, 0xB3, /* pixel 2 from indicator b (later) */
		0xB1, 0xB2, 0xB3, /* pixel 3 from indicator b */
	};

	led_strip_remap_model_compose(output, 4, mapped, indicators, states, 2, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected_both, sizeof(expected_both)), 0);

	/* Clearing "a" turns its indexes off while "b" keeps its color. */
	CHECK_EQ(led_strip_remap_model_clear(states, indicators, 2, "a"), 1);
	CHECK_EQ(memcmp(states[0].color, color_a, sizeof(color_a)), 0);

	const uint8_t expected_cleared_a[] = {
		0,    0,    0,    /* pixel 0 cleared */
		4,    5,    6,    /* pixel 1 from mapped */
		0xB1, 0xB2, 0xB3, /* pixel 2 from indicator b */
		0xB1, 0xB2, 0xB3, /* pixel 3 from indicator b */
	};

	led_strip_remap_model_compose(output, 4, mapped, indicators, states, 2, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected_cleared_a, sizeof(expected_cleared_a)), 0);

	/* Clearing "b" too returns the frame to mapped pixels plus off indexes. */
	CHECK_EQ(led_strip_remap_model_clear(states, indicators, 2, "b"), 1);
	CHECK_EQ(memcmp(states[1].color, color_b, sizeof(color_b)), 0);

	const uint8_t expected_cleared_both[] = {
		0, 0, 0, /* pixel 0 cleared */
		4, 5, 6, /* pixel 1 from mapped */
		0, 0, 0, /* pixel 2 cleared */
		0, 0, 0, /* pixel 3 cleared */
	};

	led_strip_remap_model_compose(output, 4, mapped, indicators, states, 2, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected_cleared_both, sizeof(expected_cleared_both)), 0);

	/* Setting "a" again restores its color; inactive "b" still blanks its indexes. */
	CHECK_EQ(led_strip_remap_model_set(states, indicators, 2, "a", color_a, TEST_PIXEL_SIZE),
		 1);

	const uint8_t expected_a_only[] = {
		0xA1, 0xA2, 0xA3, /* pixel 0 from indicator a */
		4,    5,    6,    /* pixel 1 from mapped */
		0,    0,    0,    /* pixel 2 blanked by inactive indicator b */
		0,    0,    0,    /* pixel 3 blanked by inactive indicator b */
	};

	led_strip_remap_model_compose(output, 4, mapped, indicators, states, 2, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected_a_only, sizeof(expected_a_only)), 0);

	/* Setting "b" again restores the full composed frame. */
	CHECK_EQ(led_strip_remap_model_set(states, indicators, 2, "b", color_b, TEST_PIXEL_SIZE),
		 1);
	led_strip_remap_model_compose(output, 4, mapped, indicators, states, 2, TEST_PIXEL_SIZE);
	CHECK_EQ(memcmp(output, expected_both, sizeof(expected_both)), 0);
}

static void test_update_duplicate_map_index_last_wins(void)
{
	const uint8_t input[] = { 1, 2, 3, 4, 5, 6 };
	const uint32_t map[] = { 0, 0 };
	uint8_t mapped[] = { 0xAA, 0xAA, 0xAA };

	led_strip_remap_model_update(mapped, input, 2, map, 2, TEST_PIXEL_SIZE);
	CHECK_EQ(mapped[0], 4);
	CHECK_EQ(mapped[1], 5);
	CHECK_EQ(mapped[2], 6);
}

static void test_pixel_size_four_preserves_scratch_byte(void)
{
	const uint8_t input[] = { 0x01, 0x02, 0x03, 0x04, 0x11, 0x12, 0x13, 0x14 };
	const uint32_t map[] = { 1, 0 };
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "ind", .led_indexes = indexes, .led_cnt = 1 },
	};
	const uint8_t color[] = { 0xA1, 0xA2, 0xA3, 0xA4 };
	const uint8_t expected_mapped[] = { 0x11, 0x12, 0x13, 0x14,
					    0x01, 0x02, 0x03, 0x04 };
	const uint8_t expected_output[] = { 0xA1, 0xA2, 0xA3, 0xA4,
					    0x01, 0x02, 0x03, 0x04, 0xAA };
	struct led_strip_remap_indicator_state states[1] = { 0 };
	uint8_t mapped[sizeof(expected_mapped)];
	uint8_t output[sizeof(expected_output)];

	memset(mapped, 0xEE, sizeof(mapped));
	led_strip_remap_model_update(mapped, input, 2, map, 2, 4);
	CHECK_EQ(memcmp(mapped, expected_mapped, sizeof(expected_mapped)), 0);

	CHECK_EQ(led_strip_remap_model_set(states, indicators, 1, "ind", color, 4), 1);
	CHECK_EQ(states[0].active, true);
	CHECK_EQ(memcmp(states[0].color, color, sizeof(color)), 0);

	memset(output, 0xAA, sizeof(output));
	led_strip_remap_model_compose(output, 2, mapped, indicators, states, 1, 4);
	CHECK_EQ(memcmp(output, expected_output, sizeof(expected_output)), 0);
}

static void test_set_clears_unused_color_bytes(void)
{
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 1 },
	};
	struct led_strip_remap_indicator_state states[1] = {
		{ .active = false, .color = { 0xAA, 0xBB, 0xCC, 0xDD } },
	};
	const uint8_t color[] = { 0x01, 0x02, 0x03 };

	CHECK_EQ(led_strip_remap_model_set(states, indicators, 1, "a", color, 3), 1);
	CHECK_EQ(states[0].active, true);
	CHECK_EQ(states[0].color[0], 0x01);
	CHECK_EQ(states[0].color[1], 0x02);
	CHECK_EQ(states[0].color[2], 0x03);
	CHECK_EQ(states[0].color[3], 0x00);
}

static void test_invalid_pixel_size_noop(void)
{
	const uint8_t input[] = { 0x01, 0x02, 0x03, 0x04 };
	const uint32_t map[] = { 0 };
	const uint32_t indexes[] = { 0 };
	const struct led_strip_remap_indicator indicators[] = {
		{ .label = "a", .led_indexes = indexes, .led_cnt = 1 },
	};
	const uint8_t color[] = { 0xC1, 0xC2, 0xC3, 0xC4 };
	struct led_strip_remap_indicator_state states[1] = {
		{ .active = false, .color = { 0x10, 0x20, 0x30, 0x40 } },
	};
	const struct led_strip_remap_indicator_state sentinel = states[0];
	uint8_t mapped[sizeof(input)];
	uint8_t output[sizeof(input)];

	memset(mapped, 0xAA, sizeof(mapped));
	memset(output, 0xBB, sizeof(output));

	led_strip_remap_model_update(mapped, input, 1, map, 1, 0);
	led_strip_remap_model_update(mapped, input, 1, map, 1,
				     LED_STRIP_REMAP_MAX_PIXEL_SIZE + 1);
	CHECK_EQ(mapped[0], 0xAA);
	CHECK_EQ(mapped[1], 0xAA);
	CHECK_EQ(mapped[2], 0xAA);
	CHECK_EQ(mapped[3], 0xAA);

	led_strip_remap_model_compose(output, 1, mapped, indicators, states, 1, 0);
	led_strip_remap_model_compose(output, 1, mapped, indicators, states, 1,
				      LED_STRIP_REMAP_MAX_PIXEL_SIZE + 1);
	CHECK_EQ(output[0], 0xBB);
	CHECK_EQ(output[1], 0xBB);
	CHECK_EQ(output[2], 0xBB);
	CHECK_EQ(output[3], 0xBB);

	CHECK_EQ(led_strip_remap_model_set(states, indicators, 1, "a", color, 0), 0);
	CHECK_EQ(led_strip_remap_model_set(states, indicators, 1, "a", color,
					   LED_STRIP_REMAP_MAX_PIXEL_SIZE + 1),
		 0);
	CHECK_EQ(memcmp(&states[0], &sentinel, sizeof(sentinel)), 0);
}

int main(void)
{
	test_constants_and_struct_shape();
	test_validation_result_values();
	test_validate_chain_mismatch();
	test_validate_map_length_mismatch();
	test_validate_invalid_arguments();
	test_validate_map_index_out_of_range();
	test_validate_indicator_index_out_of_range();
	test_validate_map_checked_before_indicators();
	test_validate_valid_configurations();
	test_update_remap_order();
	test_update_leaves_unmapped_entries_untouched();
	test_update_clamps_input_count();
	test_update_zero_count_noop();
	test_update_null_arguments_noop();
	test_compose_copies_mapped_pixels();
	test_compose_active_indicator_overwrites();
	test_compose_inactive_indicator_writes_off();
	test_compose_multiple_indicators_overlap_order();
	test_compose_zero_index_indicator();
	test_compose_indicator_with_no_indexes();
	test_compose_null_arguments_noop();
	test_set_updates_all_duplicates();
	test_set_changes_color_and_active();
	test_set_nonmatch_returns_zero();
	test_set_null_arguments_noop();
	test_set_skips_null_indicator_label();
	test_clear_deactivates_and_preserves_color();
	test_clear_nonmatch_and_already_inactive();
	test_clear_null_arguments_noop();
	test_clear_skips_null_indicator_label();
	test_set_and_clear_composition();
	test_update_duplicate_map_index_last_wins();
	test_pixel_size_four_preserves_scratch_byte();
	test_set_clears_unused_color_bytes();
	test_invalid_pixel_size_noop();

	TEST_RETURN();
}
