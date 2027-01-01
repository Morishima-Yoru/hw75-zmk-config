/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_pages.h>

#include <errno.h>
#include <string.h>

#include "test.h"

static void test_size_and_default(void)
{
	static const uint8_t order[APP_SCREEN_PAGE_COUNT] = {
		APP_SCREEN_PAGE_FUNCTIONS,
		APP_SCREEN_PAGE_VU,
		APP_SCREEN_PAGE_PET,
	};
	struct screen_pages pages;

	CHECK_EQ(sizeof(struct screen_pages), 2 * APP_SCREEN_PAGE_COUNT);
	CHECK_EQ(screen_pages_build(order, APP_SCREEN_PAGE_COUNT, NULL, 0, &pages), 0);

	CHECK_EQ(pages.order[0], APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(pages.order[1], APP_SCREEN_PAGE_VU);
	CHECK_EQ(pages.order[2], APP_SCREEN_PAGE_PET);
	CHECK_EQ(pages.disabled[0], 0);
	CHECK_EQ(pages.disabled[1], 0);
	CHECK_EQ(pages.disabled[2], 0);
	CHECK(screen_pages_valid(&pages));
	CHECK(screen_pages_is_enabled(&pages, APP_SCREEN_PAGE_FUNCTIONS));
	CHECK(screen_pages_is_enabled(&pages, APP_SCREEN_PAGE_VU));
	CHECK(screen_pages_is_enabled(&pages, APP_SCREEN_PAGE_PET));
	CHECK(!screen_pages_is_enabled(&pages, APP_SCREEN_PAGE_COUNT));
	CHECK(!screen_pages_is_enabled(&pages, 255));
	CHECK_EQ(screen_pages_first_enabled(&pages), APP_SCREEN_PAGE_FUNCTIONS);
}

static void test_build_and_valid(void)
{
	const uint8_t order_pet_func_vu[APP_SCREEN_PAGE_COUNT] = {
		APP_SCREEN_PAGE_PET,
		APP_SCREEN_PAGE_FUNCTIONS,
		APP_SCREEN_PAGE_VU,
	};
	const uint8_t disabled_vu[1] = { APP_SCREEN_PAGE_VU };
	const uint8_t disabled_two[2] = { APP_SCREEN_PAGE_FUNCTIONS, APP_SCREEN_PAGE_PET };
	const uint8_t order_bad_value[APP_SCREEN_PAGE_COUNT] = {
		APP_SCREEN_PAGE_FUNCTIONS,
		APP_SCREEN_PAGE_VU,
		APP_SCREEN_PAGE_COUNT,
	};
	const uint8_t order_duplicate[APP_SCREEN_PAGE_COUNT] = {
		APP_SCREEN_PAGE_FUNCTIONS,
		APP_SCREEN_PAGE_FUNCTIONS,
		APP_SCREEN_PAGE_VU,
	};
	const uint8_t disabled_out_of_range[1] = { APP_SCREEN_PAGE_COUNT };
	const uint8_t disabled_duplicate[2] = { APP_SCREEN_PAGE_VU, APP_SCREEN_PAGE_VU };
	const uint8_t disabled_all[APP_SCREEN_PAGE_COUNT] = {
		APP_SCREEN_PAGE_FUNCTIONS,
		APP_SCREEN_PAGE_VU,
		APP_SCREEN_PAGE_PET,
	};
	struct screen_pages pages;
	int ret;

	ret = screen_pages_build(order_pet_func_vu, APP_SCREEN_PAGE_COUNT, disabled_vu, 1,
				 &pages);
	CHECK_EQ(ret, 0);
	CHECK_EQ(pages.order[0], APP_SCREEN_PAGE_PET);
	CHECK_EQ(pages.order[1], APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(pages.order[2], APP_SCREEN_PAGE_VU);
	CHECK_EQ(pages.disabled[APP_SCREEN_PAGE_FUNCTIONS], 0);
	CHECK_EQ(pages.disabled[APP_SCREEN_PAGE_VU], 1);
	CHECK_EQ(pages.disabled[APP_SCREEN_PAGE_PET], 0);
	CHECK(screen_pages_valid(&pages));

	ret = screen_pages_build(order_pet_func_vu, APP_SCREEN_PAGE_COUNT, NULL, 0, &pages);
	CHECK_EQ(ret, 0);
	CHECK(screen_pages_valid(&pages));

	ret = screen_pages_build(order_pet_func_vu, APP_SCREEN_PAGE_COUNT, disabled_two, 2,
				 &pages);
	CHECK_EQ(ret, 0);
	CHECK(!screen_pages_is_enabled(&pages, APP_SCREEN_PAGE_FUNCTIONS));
	CHECK(screen_pages_is_enabled(&pages, APP_SCREEN_PAGE_VU));
	CHECK(!screen_pages_is_enabled(&pages, APP_SCREEN_PAGE_PET));

	CHECK_EQ(screen_pages_build(NULL, APP_SCREEN_PAGE_COUNT, NULL, 0, &pages), -EINVAL);
	CHECK_EQ(screen_pages_build(order_pet_func_vu, APP_SCREEN_PAGE_COUNT - 1, NULL, 0,
				    &pages),
		 -EINVAL);
	CHECK_EQ(screen_pages_build(order_pet_func_vu, APP_SCREEN_PAGE_COUNT + 1, NULL, 0,
				    &pages),
		 -EINVAL);
	CHECK_EQ(screen_pages_build(order_pet_func_vu, APP_SCREEN_PAGE_COUNT, NULL, 1,
				    &pages),
		 -EINVAL);
	CHECK_EQ(screen_pages_build(order_pet_func_vu, APP_SCREEN_PAGE_COUNT, disabled_vu,
				    APP_SCREEN_PAGE_COUNT + 1, &pages),
		 -EINVAL);
	CHECK_EQ(screen_pages_build(order_bad_value, APP_SCREEN_PAGE_COUNT, NULL, 0,
				    &pages),
		 -EINVAL);
	CHECK_EQ(screen_pages_build(order_duplicate, APP_SCREEN_PAGE_COUNT, NULL, 0,
				    &pages),
		 -EINVAL);
	CHECK_EQ(screen_pages_build(order_pet_func_vu, APP_SCREEN_PAGE_COUNT,
				    disabled_out_of_range, 1, &pages),
		 -EINVAL);
	CHECK_EQ(screen_pages_build(order_pet_func_vu, APP_SCREEN_PAGE_COUNT,
				    disabled_duplicate, 2, &pages),
		 -EINVAL);
	CHECK_EQ(screen_pages_build(order_pet_func_vu, APP_SCREEN_PAGE_COUNT, disabled_all,
				    APP_SCREEN_PAGE_COUNT, &pages),
		 -EINVAL);

	memset(&pages, 0x5A, sizeof(pages));
	CHECK_EQ(screen_pages_build(order_duplicate, APP_SCREEN_PAGE_COUNT, NULL, 0,
				    &pages),
		 -EINVAL);
	CHECK_EQ(pages.order[0], 0x5A);
}

static void test_valid_predicate(void)
{
	struct screen_pages pages = {
		.order = { APP_SCREEN_PAGE_PET, APP_SCREEN_PAGE_FUNCTIONS,
			   APP_SCREEN_PAGE_VU },
		.disabled = { 0, 1, 0 },
	};

	CHECK(screen_pages_valid(&pages));

	pages.disabled[APP_SCREEN_PAGE_VU] = 2;
	CHECK(!screen_pages_valid(&pages));
	pages.disabled[APP_SCREEN_PAGE_VU] = 1;

	pages.order[2] = APP_SCREEN_PAGE_PET;
	CHECK(!screen_pages_valid(&pages));
	pages.order[2] = APP_SCREEN_PAGE_VU;

	pages.order[2] = APP_SCREEN_PAGE_COUNT;
	CHECK(!screen_pages_valid(&pages));
	pages.order[2] = APP_SCREEN_PAGE_VU;

	pages.disabled[APP_SCREEN_PAGE_FUNCTIONS] = 1;
	pages.disabled[APP_SCREEN_PAGE_PET] = 1;
	CHECK(!screen_pages_valid(&pages));

	pages.disabled[APP_SCREEN_PAGE_PET] = 0;
	CHECK(screen_pages_valid(&pages));
}

static void test_first_enabled_order(void)
{
	struct screen_pages pages = {
		.order = { APP_SCREEN_PAGE_PET, APP_SCREEN_PAGE_FUNCTIONS,
			   APP_SCREEN_PAGE_VU },
		.disabled = { 0, 0, 0 },
	};

	CHECK_EQ(screen_pages_first_enabled(&pages), APP_SCREEN_PAGE_PET);

	pages.disabled[APP_SCREEN_PAGE_PET] = 1;
	CHECK_EQ(screen_pages_first_enabled(&pages), APP_SCREEN_PAGE_FUNCTIONS);

	pages.disabled[APP_SCREEN_PAGE_FUNCTIONS] = 1;
	CHECK_EQ(screen_pages_first_enabled(&pages), APP_SCREEN_PAGE_VU);

	pages.disabled[APP_SCREEN_PAGE_VU] = 1;
	CHECK_EQ(screen_pages_first_enabled(&pages), APP_SCREEN_PAGE_FUNCTIONS);
}

static void test_resolve(void)
{
	struct screen_pages pages = {
		.order = { APP_SCREEN_PAGE_PET, APP_SCREEN_PAGE_FUNCTIONS,
			   APP_SCREEN_PAGE_VU },
		.disabled = { 0, 0, 0 },
	};

	CHECK_EQ(screen_pages_resolve(&pages, APP_SCREEN_PAGE_FUNCTIONS),
		 APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(screen_pages_resolve(&pages, APP_SCREEN_PAGE_VU), APP_SCREEN_PAGE_VU);
	CHECK_EQ(screen_pages_resolve(&pages, APP_SCREEN_PAGE_COUNT),
		 APP_SCREEN_PAGE_PET);
	CHECK_EQ(screen_pages_resolve(&pages, 255), APP_SCREEN_PAGE_PET);

	pages.disabled[APP_SCREEN_PAGE_FUNCTIONS] = 1;
	CHECK_EQ(screen_pages_resolve(&pages, APP_SCREEN_PAGE_FUNCTIONS),
		 APP_SCREEN_PAGE_PET);
	CHECK_EQ(screen_pages_resolve(&pages, APP_SCREEN_PAGE_VU), APP_SCREEN_PAGE_VU);
	CHECK_EQ(screen_pages_resolve(&pages, APP_SCREEN_PAGE_COUNT),
		 APP_SCREEN_PAGE_PET);

	pages.disabled[APP_SCREEN_PAGE_PET] = 1;
	pages.disabled[APP_SCREEN_PAGE_VU] = 1;
	CHECK_EQ(screen_pages_resolve(&pages, APP_SCREEN_PAGE_COUNT),
		 APP_SCREEN_PAGE_FUNCTIONS);
}

static void test_step_worked_examples(void)
{
	struct screen_pages pages = {
		.order = { APP_SCREEN_PAGE_PET, APP_SCREEN_PAGE_FUNCTIONS,
			   APP_SCREEN_PAGE_VU },
		.disabled = { 0, 1, 0 },
	};
	struct screen_pages rotated = {
		.order = { APP_SCREEN_PAGE_VU, APP_SCREEN_PAGE_PET,
			   APP_SCREEN_PAGE_FUNCTIONS },
		.disabled = { 0, 0, 1 },
	};
	uint8_t next = 0xFF;

	/* VU disabled: PET <-> FUNCTIONS only. */
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_PET, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_FUNCTIONS);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_PET, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_FUNCTIONS);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_FUNCTIONS, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_PET);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_FUNCTIONS, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_PET);

	/* All pages enabled: wrap both directions in order. */
	pages.disabled[APP_SCREEN_PAGE_VU] = 0;
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_PET, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_FUNCTIONS);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_FUNCTIONS, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_VU);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_VU, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_PET);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_PET, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_VU);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_VU, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_FUNCTIONS);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_FUNCTIONS, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_PET);

	/* Disabled page in the middle is skipped in both directions. */
	pages.disabled[APP_SCREEN_PAGE_FUNCTIONS] = 1;
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_PET, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_VU);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_VU, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_PET);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_PET, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_VU);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_VU, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_PET);

	/* Order matters: VU -> FUNCTIONS wraps past disabled PET. */
	CHECK(screen_pages_step(&rotated, APP_SCREEN_PAGE_VU, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_FUNCTIONS);
	CHECK(screen_pages_step(&rotated, APP_SCREEN_PAGE_FUNCTIONS, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_VU);
	CHECK(screen_pages_step(&rotated, APP_SCREEN_PAGE_VU, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_FUNCTIONS);
	CHECK(screen_pages_step(&rotated, APP_SCREEN_PAGE_FUNCTIONS, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_VU);
}

static void test_step_invalid_current(void)
{
	struct screen_pages pages = {
		.order = { APP_SCREEN_PAGE_PET, APP_SCREEN_PAGE_FUNCTIONS,
			   APP_SCREEN_PAGE_VU },
		.disabled = { 0, 1, 0 },
	};
	uint8_t next = 0xFF;

	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_VU, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_PET);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_VU, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_PET);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_COUNT, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_PET);
	CHECK(screen_pages_step(&pages, 255, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_PET);

	/* Disabled current always resolves to first enabled, regardless of step. */
	pages.disabled[APP_SCREEN_PAGE_PET] = 1;
	pages.disabled[APP_SCREEN_PAGE_VU] = 0;
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_PET, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_FUNCTIONS);
	CHECK(screen_pages_step(&pages, APP_SCREEN_PAGE_PET, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_FUNCTIONS);
}

static void test_step_single_and_none_enabled(void)
{
	struct screen_pages single = {
		.order = { APP_SCREEN_PAGE_PET, APP_SCREEN_PAGE_FUNCTIONS,
			   APP_SCREEN_PAGE_VU },
		.disabled = { 1, 0, 1 },
	};
	struct screen_pages none = {
		.order = { APP_SCREEN_PAGE_PET, APP_SCREEN_PAGE_FUNCTIONS,
			   APP_SCREEN_PAGE_VU },
		.disabled = { 1, 1, 1 },
	};
	uint8_t next = 0xFF;

	CHECK(screen_pages_step(&single, APP_SCREEN_PAGE_VU, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_VU);
	CHECK(screen_pages_step(&single, APP_SCREEN_PAGE_VU, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_VU);
	CHECK(screen_pages_step(&single, APP_SCREEN_PAGE_PET, 1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_VU);
	CHECK(screen_pages_step(&single, APP_SCREEN_PAGE_COUNT, -1, &next));
	CHECK_EQ(next, APP_SCREEN_PAGE_VU);

	CHECK(!screen_pages_step(&none, APP_SCREEN_PAGE_PET, 1, &next));
	CHECK(!screen_pages_step(&none, APP_SCREEN_PAGE_PET, -1, &next));
	CHECK(!screen_pages_step(&none, APP_SCREEN_PAGE_FUNCTIONS, 1, &next));
}

int main(void)
{
	test_size_and_default();
	test_build_and_valid();
	test_valid_predicate();
	test_first_enabled_order();
	test_resolve();
	test_step_worked_examples();
	test_step_invalid_current();
	test_step_single_and_none_enabled();

	TEST_RETURN();
}
