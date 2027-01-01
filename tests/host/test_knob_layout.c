/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <errno.h>
#include <stdint.h>
#include <string.h>

#include <app/knob_layout.h>

#include "test.h"

static bool arr_eq(const uint8_t *actual, const uint8_t *expected, size_t count)
{
	return memcmp(actual, expected, count) == 0;
}

static void test_entries_valid_accepts_permutation(void)
{
	const uint8_t order[] = { 0, 1, 2 };
	const uint8_t disabled[] = { 0, 0, 0 };

	CHECK(knob_layout_entries_valid(order, disabled, 3));
}

static void test_entries_valid_accepts_reordered_and_disabled(void)
{
	const uint8_t order[] = { 2, 0, 1 };
	const uint8_t disabled[] = { 1, 0, 1 };

	CHECK(knob_layout_entries_valid(order, disabled, 3));
}

static void test_entries_valid_rejects_duplicate_layer(void)
{
	const uint8_t order[] = { 0, 0, 2 };
	const uint8_t disabled[] = { 0, 0, 0 };

	CHECK(!knob_layout_entries_valid(order, disabled, 3));
}

static void test_entries_valid_rejects_out_of_range_layer(void)
{
	const uint8_t order[] = { 0, 1, 3 };
	const uint8_t disabled[] = { 0, 0, 0 };

	CHECK(!knob_layout_entries_valid(order, disabled, 3));
}

static void test_entries_valid_rejects_disabled_byte(void)
{
	const uint8_t order[] = { 0, 1, 2 };
	const uint8_t disabled[] = { 0, 2, 0 };

	CHECK(!knob_layout_entries_valid(order, disabled, 3));
}

static void test_entries_valid_count_one(void)
{
	const uint8_t valid_order[] = { 0 };
	const uint8_t valid_disabled[] = { 1 };
	const uint8_t invalid_order[] = { 1 };
	const uint8_t invalid_disabled[] = { 0 };

	CHECK(knob_layout_entries_valid(valid_order, valid_disabled, 1));
	CHECK(!knob_layout_entries_valid(invalid_order, invalid_disabled, 1));
}

static void test_migrate_v1_keeps_first_enabled_in_order(void)
{
	const uint8_t order[] = { 3, 1, 2, 0 };
	const uint8_t disabled[] = { 0, 0, 0, 0 };
	const uint8_t expected_order[] = { 3, 1, 2, 0, 4 };
	const uint8_t expected_disabled[] = { 1, 1, 1, 0, 1 };
	uint8_t out_order[5] = { 0 };
	uint8_t out_disabled[5] = { 0 };

	CHECK_EQ(knob_layout_migrate(out_order, out_disabled, order, disabled, 4, 5), 3);
	CHECK(arr_eq(out_order, expected_order, sizeof(expected_order)));
	CHECK(arr_eq(out_disabled, expected_disabled, sizeof(expected_disabled)));
}

static void test_migrate_v1_skips_disabled_and_appends_new_layers(void)
{
	const uint8_t order[] = { 2, 0, 1, 3 };
	const uint8_t disabled[] = { 0, 0, 1, 0 };
	const uint8_t expected_order[] = { 2, 0, 1, 3, 4, 5 };
	const uint8_t expected_disabled[] = { 0, 1, 1, 1, 1, 1 };
	uint8_t out_order[6] = { 0 };
	uint8_t out_disabled[6] = { 0 };

	CHECK_EQ(knob_layout_migrate(out_order, out_disabled, order, disabled, 4, 6), 0);
	CHECK(arr_eq(out_order, expected_order, sizeof(expected_order)));
	CHECK(arr_eq(out_disabled, expected_disabled, sizeof(expected_disabled)));
}

static void test_migrate_v1_all_disabled_defaults_to_layer_zero(void)
{
	const uint8_t order[] = { 1, 0, 2, 3 };
	const uint8_t disabled[] = { 1, 1, 1, 1 };
	const uint8_t expected_order[] = { 1, 0, 2, 3, 4 };
	const uint8_t expected_disabled[] = { 0, 1, 1, 1, 1 };
	uint8_t out_order[5] = { 0 };
	uint8_t out_disabled[5] = { 0 };

	CHECK_EQ(knob_layout_migrate(out_order, out_disabled, order, disabled, 4, 5), 0);
	CHECK(arr_eq(out_order, expected_order, sizeof(expected_order)));
	CHECK(arr_eq(out_disabled, expected_disabled, sizeof(expected_disabled)));
}

static void test_migrate_v2_keeps_legacy_keybind_slot(void)
{
	const uint8_t order[] = { 1, 2, 3, 4, 0 };
	const uint8_t disabled[] = { 1, 1, 0, 0, 0 };
	const uint8_t expected_order[] = { 1, 2, 3, 4, 0 };
	const uint8_t expected_disabled[] = { 1, 1, 1, 1, 0 };
	uint8_t out_order[5] = { 0 };
	uint8_t out_disabled[5] = { 0 };

	CHECK_EQ(knob_layout_migrate(out_order, out_disabled, order, disabled, 5, 5), 4);
	CHECK(arr_eq(out_order, expected_order, sizeof(expected_order)));
	CHECK(arr_eq(out_disabled, expected_disabled, sizeof(expected_disabled)));
}

static void test_migrate_v2_falls_back_to_order_when_last_disabled(void)
{
	/*
	 * disabled is indexed by layer id, not by slot position:
	 * order {2,0,4,1,3}, only layer 1 enabled.
	 */
	const uint8_t order[] = { 2, 0, 4, 1, 3 };
	const uint8_t disabled[] = { 1, 0, 1, 1, 1 };
	const uint8_t expected_order[] = { 2, 0, 4, 1, 3 };
	const uint8_t expected_disabled[] = { 1, 0, 1, 1, 1 };
	uint8_t out_order[5] = { 0 };
	uint8_t out_disabled[5] = { 0 };

	CHECK_EQ(knob_layout_migrate(out_order, out_disabled, order, disabled, 5, 5), 1);
	CHECK(arr_eq(out_order, expected_order, sizeof(expected_order)));
	CHECK(arr_eq(out_disabled, expected_disabled, sizeof(expected_disabled)));
}

static void test_migrate_v2_all_disabled_defaults_to_layer_zero(void)
{
	const uint8_t order[] = { 4, 3, 2, 1, 0 };
	const uint8_t disabled[] = { 1, 1, 1, 1, 1 };
	const uint8_t expected_order[] = { 4, 3, 2, 1, 0 };
	const uint8_t expected_disabled[] = { 0, 1, 1, 1, 1 };
	uint8_t out_order[5] = { 0 };
	uint8_t out_disabled[5] = { 0 };

	CHECK_EQ(knob_layout_migrate(out_order, out_disabled, order, disabled, 5, 5), 0);
	CHECK(arr_eq(out_order, expected_order, sizeof(expected_order)));
	CHECK(arr_eq(out_disabled, expected_disabled, sizeof(expected_disabled)));
}

static void test_set_valid_order_and_disabled_subset(void)
{
	const uint8_t order[] = { 2, 0, 4, 1, 3 };
	const uint8_t disabled[] = { 1, 3 };
	const uint8_t expected[] = { 0, 1, 0, 1, 0 };
	uint8_t out[5] = { 9, 9, 9, 9, 9 };

	CHECK_EQ(knob_layout_set(out, order, 5, disabled, 2, 5), 0);
	CHECK(arr_eq(out, expected, sizeof(expected)));
}

static void test_set_duplicate_disabled_entries_allowed(void)
{
	const uint8_t order[] = { 0, 1, 2, 3, 4 };
	const uint8_t disabled[] = { 2, 2 };
	const uint8_t expected[] = { 0, 0, 1, 0, 0 };
	uint8_t out[5] = { 9, 9, 9, 9, 9 };

	CHECK_EQ(knob_layout_set(out, order, 5, disabled, 2, 5), 0);
	CHECK(arr_eq(out, expected, sizeof(expected)));
}

static void test_set_no_disabled_zeros_output(void)
{
	const uint8_t order[] = { 4, 3, 2, 1, 0 };
	const uint8_t expected[] = { 0, 0, 0, 0, 0 };
	uint8_t out[5] = { 9, 9, 9, 9, 9 };

	CHECK_EQ(knob_layout_set(out, order, 5, NULL, 0, 5), 0);
	CHECK(arr_eq(out, expected, sizeof(expected)));
}

static void test_set_rejects_duplicate_order_without_writing(void)
{
	const uint8_t order[] = { 0, 1, 1, 2, 3 };
	const uint8_t sentinel[] = { 7, 7, 7, 7, 7 };
	uint8_t out[5] = { 7, 7, 7, 7, 7 };

	CHECK_EQ(knob_layout_set(out, order, 5, NULL, 0, 5), -EINVAL);
	CHECK(arr_eq(out, sentinel, sizeof(sentinel)));
}

static void test_set_rejects_out_of_range_order_without_writing(void)
{
	const uint8_t order[] = { 0, 1, 2, 3, 5 };
	const uint8_t sentinel[] = { 7, 7, 7, 7, 7 };
	uint8_t out[5] = { 7, 7, 7, 7, 7 };

	CHECK_EQ(knob_layout_set(out, order, 5, NULL, 0, 5), -EINVAL);
	CHECK(arr_eq(out, sentinel, sizeof(sentinel)));
}

static void test_set_rejects_wrong_order_count_and_null_order(void)
{
	const uint8_t order[] = { 0, 1, 2, 3 };
	const uint8_t sentinel[] = { 7, 7, 7, 7, 7 };
	uint8_t out[5] = { 7, 7, 7, 7, 7 };

	CHECK_EQ(knob_layout_set(out, order, 4, NULL, 0, 5), -EINVAL);
	CHECK(arr_eq(out, sentinel, sizeof(sentinel)));
	CHECK_EQ(knob_layout_set(out, NULL, 5, NULL, 0, 5), -EINVAL);
	CHECK(arr_eq(out, sentinel, sizeof(sentinel)));
}

static void test_set_rejects_out_of_range_disabled_without_writing(void)
{
	const uint8_t order[] = { 0, 1, 2, 3, 4 };
	const uint8_t disabled[] = { 1, 5 };
	const uint8_t sentinel[] = { 7, 7, 7, 7, 7 };
	uint8_t out[5] = { 7, 7, 7, 7, 7 };

	CHECK_EQ(knob_layout_set(out, order, 5, disabled, 2, 5), -EINVAL);
	CHECK(arr_eq(out, sentinel, sizeof(sentinel)));
}

static void test_set_null_disabled_with_nonzero_count(void)
{
	const uint8_t order[] = { 0, 1, 2, 3, 4 };
	const uint8_t sentinel[] = { 7, 7, 7, 7, 7 };
	uint8_t out[5] = { 7, 7, 7, 7, 7 };

	CHECK_EQ(knob_layout_set(out, order, 5, NULL, 1, 5), -EINVAL);
	CHECK(arr_eq(out, sentinel, sizeof(sentinel)));
}

static void test_set_rejects_null_output(void)
{
	const uint8_t order[] = { 0, 1, 2, 3, 4 };

	CHECK_EQ(knob_layout_set(NULL, order, 5, NULL, 0, 5), -EINVAL);
}

static void test_first_enabled_skips_disabled(void)
{
	const uint8_t order[] = { 2, 0, 1 };
	const uint8_t disabled[] = { 0, 0, 1 };

	CHECK_EQ(knob_layout_first_enabled(order, disabled, 3), 0);
}

static void test_first_enabled_returns_first_order_entry_when_enabled(void)
{
	const uint8_t order[] = { 2, 1, 0 };
	const uint8_t disabled[] = { 1, 1, 0 };

	CHECK_EQ(knob_layout_first_enabled(order, disabled, 3), 2);
}

static void test_first_enabled_single_enabled_layer(void)
{
	const uint8_t order[] = { 1, 0, 2 };
	const uint8_t disabled[] = { 1, 0, 1 };

	CHECK_EQ(knob_layout_first_enabled(order, disabled, 3), 1);
}

static void test_first_enabled_none_enabled(void)
{
	const uint8_t order[] = { 2, 1, 0 };
	const uint8_t disabled[] = { 1, 1, 1 };

	CHECK_EQ(knob_layout_first_enabled(order, disabled, 3), -1);
}

static void test_first_enabled_skips_out_of_range_entry(void)
{
	const uint8_t order[] = { 5, 1, 0 };
	const uint8_t disabled[] = { 0, 0, 0 };

	CHECK_EQ(knob_layout_first_enabled(order, disabled, 3), 1);
}

int main(void)
{
	test_entries_valid_accepts_permutation();
	test_entries_valid_accepts_reordered_and_disabled();
	test_entries_valid_rejects_duplicate_layer();
	test_entries_valid_rejects_out_of_range_layer();
	test_entries_valid_rejects_disabled_byte();
	test_entries_valid_count_one();
	test_migrate_v1_keeps_first_enabled_in_order();
	test_migrate_v1_skips_disabled_and_appends_new_layers();
	test_migrate_v1_all_disabled_defaults_to_layer_zero();
	test_migrate_v2_keeps_legacy_keybind_slot();
	test_migrate_v2_falls_back_to_order_when_last_disabled();
	test_migrate_v2_all_disabled_defaults_to_layer_zero();
	test_set_valid_order_and_disabled_subset();
	test_set_duplicate_disabled_entries_allowed();
	test_set_no_disabled_zeros_output();
	test_set_rejects_duplicate_order_without_writing();
	test_set_rejects_out_of_range_order_without_writing();
	test_set_rejects_wrong_order_count_and_null_order();
	test_set_rejects_out_of_range_disabled_without_writing();
	test_set_null_disabled_with_nonzero_count();
	test_set_rejects_null_output();
	test_first_enabled_skips_disabled();
	test_first_enabled_returns_first_order_entry_when_enabled();
	test_first_enabled_single_enabled_layer();
	test_first_enabled_none_enabled();
	test_first_enabled_skips_out_of_range_entry();

	TEST_RETURN();
}
