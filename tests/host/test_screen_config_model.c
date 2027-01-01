/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_config_model.h>

#include <string.h>

#include "test.h"

static const struct app_screen_config default_config = {
	.long_press_ms = APP_SCREEN_LONG_PRESS_MS_DEFAULT,
	.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_DEFAULT,
	.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_DEFAULT,
};

static const struct screen_pages default_pages = {
	.order = { APP_SCREEN_PAGE_FUNCTIONS, APP_SCREEN_PAGE_VU, APP_SCREEN_PAGE_PET },
	.disabled = { 0, 0, 0 },
};

static bool update_equal(const struct screen_config_model_update *a,
			 const struct screen_config_model_update *b)
{
	return memcmp(a, b, sizeof(*a)) == 0;
}

static void test_clamp(void)
{
	struct app_screen_config in = default_config;
	struct app_screen_config out;

	out = screen_config_model_clamp(&in);
	CHECK_EQ(out.long_press_ms, APP_SCREEN_LONG_PRESS_MS_DEFAULT);
	CHECK_EQ(out.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_DEFAULT);
	CHECK_EQ(out.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_DEFAULT);

	in.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MIN;
	in.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MIN;
	in.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MIN;
	out = screen_config_model_clamp(&in);
	CHECK_EQ(out.long_press_ms, APP_SCREEN_LONG_PRESS_MS_MIN);
	CHECK_EQ(out.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_MIN);
	CHECK_EQ(out.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MIN);

	in.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MAX;
	in.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MAX;
	in.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MAX;
	out = screen_config_model_clamp(&in);
	CHECK_EQ(out.long_press_ms, APP_SCREEN_LONG_PRESS_MS_MAX);
	CHECK_EQ(out.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_MAX);
	CHECK_EQ(out.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MAX);

	in.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MIN - 1;
	in.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MIN - 1;
	in.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MIN - 1;
	out = screen_config_model_clamp(&in);
	CHECK_EQ(out.long_press_ms, APP_SCREEN_LONG_PRESS_MS_MIN);
	CHECK_EQ(out.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_MIN);
	CHECK_EQ(out.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MIN);

	in.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MAX + 1;
	in.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MAX + 1;
	in.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MAX + 1;
	out = screen_config_model_clamp(&in);
	CHECK_EQ(out.long_press_ms, APP_SCREEN_LONG_PRESS_MS_MAX);
	CHECK_EQ(out.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_MAX);
	CHECK_EQ(out.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MAX);

	in.long_press_ms = 0;
	in.heat_half_life_ms = 0;
	in.wpm_window_s = 65535;
	out = screen_config_model_clamp(&in);
	CHECK_EQ(out.long_press_ms, APP_SCREEN_LONG_PRESS_MS_MIN);
	CHECK_EQ(out.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_MIN);
	CHECK_EQ(out.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MAX);
}

static void test_config_valid(void)
{
	struct app_screen_config cfg = default_config;

	CHECK(screen_config_model_config_valid(&cfg));
	CHECK(!screen_config_model_config_valid(NULL));

	cfg = default_config;
	cfg.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MIN;
	CHECK(screen_config_model_config_valid(&cfg));
	cfg.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MIN - 1;
	CHECK(!screen_config_model_config_valid(&cfg));
	cfg.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MAX;
	CHECK(screen_config_model_config_valid(&cfg));
	cfg.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MAX + 1;
	CHECK(!screen_config_model_config_valid(&cfg));

	cfg = default_config;
	cfg.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MIN;
	CHECK(screen_config_model_config_valid(&cfg));
	cfg.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MIN - 1;
	CHECK(!screen_config_model_config_valid(&cfg));
	cfg.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MAX;
	CHECK(screen_config_model_config_valid(&cfg));
	cfg.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MAX + 1;
	CHECK(!screen_config_model_config_valid(&cfg));

	cfg = default_config;
	cfg.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MIN;
	CHECK(screen_config_model_config_valid(&cfg));
	cfg.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MIN - 1;
	CHECK(!screen_config_model_config_valid(&cfg));
	cfg.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MAX;
	CHECK(screen_config_model_config_valid(&cfg));
	cfg.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MAX + 1;
	CHECK(!screen_config_model_config_valid(&cfg));
}

static void test_page_language_valid(void)
{
	CHECK(screen_config_model_page_valid(0));
	CHECK(screen_config_model_page_valid(APP_SCREEN_PAGE_COUNT - 1));
	CHECK(!screen_config_model_page_valid(APP_SCREEN_PAGE_COUNT));
	CHECK(!screen_config_model_page_valid(255));

	CHECK(screen_config_model_language_valid(0));
	CHECK(screen_config_model_language_valid(APP_SCREEN_LANGUAGE_COUNT - 1));
	CHECK(!screen_config_model_language_valid(APP_SCREEN_LANGUAGE_COUNT));
	CHECK(!screen_config_model_language_valid(255));
}

static void test_decode_config(void)
{
	struct app_screen_config source = default_config;
	struct app_screen_config out = {
		.long_press_ms = 1,
		.heat_half_life_ms = 2,
		.wpm_window_s = 3,
	};
	struct app_screen_config before = out;
	uint8_t short_buf[sizeof(struct app_screen_config) - 1];
	uint8_t long_buf[sizeof(struct app_screen_config) + 1];

	CHECK(screen_config_model_decode_config(&source, sizeof(source), &out));
	CHECK_EQ(out.long_press_ms, APP_SCREEN_LONG_PRESS_MS_DEFAULT);
	CHECK_EQ(out.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_DEFAULT);
	CHECK_EQ(out.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_DEFAULT);

	source.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MIN;
	source.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MAX;
	source.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MIN;
	CHECK(screen_config_model_decode_config(&source, sizeof(source), &out));
	CHECK_EQ(out.long_press_ms, APP_SCREEN_LONG_PRESS_MS_MIN);
	CHECK_EQ(out.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_MAX);
	CHECK_EQ(out.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MIN);

	memset(short_buf, 0, sizeof(short_buf));
	memset(long_buf, 0, sizeof(long_buf));
	out = before;
	CHECK(!screen_config_model_decode_config(short_buf, sizeof(short_buf), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);
	CHECK(!screen_config_model_decode_config(long_buf, sizeof(long_buf), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);
	CHECK(!screen_config_model_decode_config(&source, 0, &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);
	CHECK(!screen_config_model_decode_config(NULL, sizeof(source), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);

	source = default_config;
	source.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MIN - 1;
	CHECK(!screen_config_model_decode_config(&source, sizeof(source), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);
	source = default_config;
	source.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MAX + 1;
	CHECK(!screen_config_model_decode_config(&source, sizeof(source), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);
	source = default_config;
	source.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MIN - 1;
	CHECK(!screen_config_model_decode_config(&source, sizeof(source), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);
}

static void test_decode_page_and_language(void)
{
	uint8_t value;
	uint8_t before = 0xA5;
	uint8_t extra[2] = { 0, 0 };

	value = 0xFF;
	CHECK(screen_config_model_decode_page(&(uint8_t){ 0 }, 1, &value));
	CHECK_EQ(value, 0);
	value = 0xFF;
	CHECK(screen_config_model_decode_page(
		&(uint8_t){ APP_SCREEN_PAGE_COUNT - 1 }, 1, &value));
	CHECK_EQ(value, APP_SCREEN_PAGE_COUNT - 1);

	value = before;
	CHECK(!screen_config_model_decode_page(&(uint8_t){ APP_SCREEN_PAGE_COUNT }, 1,
						&value));
	CHECK_EQ(value, before);
	CHECK(!screen_config_model_decode_page(&(uint8_t){ 255 }, 1, &value));
	CHECK_EQ(value, before);
	CHECK(!screen_config_model_decode_page(&(uint8_t){ 0 }, 0, &value));
	CHECK_EQ(value, before);
	CHECK(!screen_config_model_decode_page(extra, 2, &value));
	CHECK_EQ(value, before);
	CHECK(!screen_config_model_decode_page(NULL, 1, &value));
	CHECK_EQ(value, before);

	value = 0xFF;
	CHECK(screen_config_model_decode_language(&(uint8_t){ 0 }, 1, &value));
	CHECK_EQ(value, 0);
	value = 0xFF;
	CHECK(screen_config_model_decode_language(
		&(uint8_t){ APP_SCREEN_LANGUAGE_COUNT - 1 }, 1, &value));
	CHECK_EQ(value, APP_SCREEN_LANGUAGE_COUNT - 1);

	value = before;
	CHECK(!screen_config_model_decode_language(
		&(uint8_t){ APP_SCREEN_LANGUAGE_COUNT }, 1, &value));
	CHECK_EQ(value, before);
	CHECK(!screen_config_model_decode_language(&(uint8_t){ 255 }, 1, &value));
	CHECK_EQ(value, before);
	CHECK(!screen_config_model_decode_language(&(uint8_t){ 0 }, 0, &value));
	CHECK_EQ(value, before);
	CHECK(!screen_config_model_decode_language(extra, 2, &value));
	CHECK_EQ(value, before);
	CHECK(!screen_config_model_decode_language(NULL, 1, &value));
	CHECK_EQ(value, before);
}

static void test_decode_pages(void)
{
	struct screen_pages source = {
		.order = { APP_SCREEN_PAGE_PET, APP_SCREEN_PAGE_FUNCTIONS,
			   APP_SCREEN_PAGE_VU },
		.disabled = { 0, 1, 0 },
	};
	struct screen_pages out;
	struct screen_pages before;
	uint8_t short_buf[sizeof(struct screen_pages) - 1];
	uint8_t long_buf[sizeof(struct screen_pages) + 1];

	memset(&out, 0x5A, sizeof(out));
	CHECK(screen_config_model_decode_pages(&source, sizeof(source), &out));
	CHECK(memcmp(&out, &source, sizeof(out)) == 0);

	memset(&before, 0x5A, sizeof(before));
	out = before;
	memset(short_buf, 0, sizeof(short_buf));
	memset(long_buf, 0, sizeof(long_buf));
	CHECK(!screen_config_model_decode_pages(short_buf, sizeof(short_buf), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);
	CHECK(!screen_config_model_decode_pages(long_buf, sizeof(long_buf), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);
	CHECK(!screen_config_model_decode_pages(&source, 0, &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);
	CHECK(!screen_config_model_decode_pages(NULL, sizeof(source), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);

	source.disabled[APP_SCREEN_PAGE_VU] = 2;
	CHECK(!screen_config_model_decode_pages(&source, sizeof(source), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);

	source = default_pages;
	source.order[1] = APP_SCREEN_PAGE_FUNCTIONS;
	CHECK(!screen_config_model_decode_pages(&source, sizeof(source), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);

	source = default_pages;
	source.order[2] = APP_SCREEN_PAGE_COUNT;
	CHECK(!screen_config_model_decode_pages(&source, sizeof(source), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);

	source = default_pages;
	source.disabled[APP_SCREEN_PAGE_FUNCTIONS] = 1;
	source.disabled[APP_SCREEN_PAGE_VU] = 1;
	source.disabled[APP_SCREEN_PAGE_PET] = 1;
	CHECK(!screen_config_model_decode_pages(&source, sizeof(source), &out));
	CHECK(memcmp(&out, &before, sizeof(out)) == 0);
}

static void test_effective_page(void)
{
	struct screen_pages pages = {
		.order = { APP_SCREEN_PAGE_PET, APP_SCREEN_PAGE_FUNCTIONS,
			   APP_SCREEN_PAGE_VU },
		.disabled = { 0, 1, 0 },
	};

	CHECK_EQ(screen_config_model_effective_page(&pages, APP_SCREEN_PAGE_PET),
		 APP_SCREEN_PAGE_PET);
	CHECK_EQ(screen_config_model_effective_page(&pages, APP_SCREEN_PAGE_VU),
		 APP_SCREEN_PAGE_PET);
	CHECK_EQ(screen_config_model_effective_page(&pages,
						    APP_SCREEN_PAGE_FUNCTIONS),
		 APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(screen_config_model_effective_page(&pages, APP_SCREEN_PAGE_COUNT),
		 APP_SCREEN_PAGE_PET);

	pages.disabled[APP_SCREEN_PAGE_PET] = 1;
	CHECK_EQ(screen_config_model_effective_page(&pages, APP_SCREEN_PAGE_PET),
		 APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(screen_config_model_effective_page(&pages, APP_SCREEN_PAGE_VU),
		 APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(screen_config_model_effective_page(&pages,
						    APP_SCREEN_PAGE_FUNCTIONS),
		 APP_SCREEN_PAGE_FUNCTIONS);

	pages.disabled[APP_SCREEN_PAGE_FUNCTIONS] = 1;
	CHECK_EQ(screen_config_model_effective_page(&pages, APP_SCREEN_PAGE_VU),
		 APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(screen_config_model_effective_page(NULL, APP_SCREEN_PAGE_VU),
		 APP_SCREEN_PAGE_FUNCTIONS);
}

static bool apply_request(const struct screen_config_request *req,
			  const struct app_screen_config *current,
			  const struct screen_pages *pages,
			  struct screen_config_model_update *out)
{
	return screen_config_model_apply_update(req, current, pages, out);
}

static void test_apply_noop(void)
{
	struct screen_config_request req;
	struct screen_config_model_update out;

	memset(&req, 0, sizeof(req));
	memset(&out, 0xAA, sizeof(out));
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(!out.config_changed);
	CHECK_EQ(out.config.long_press_ms, APP_SCREEN_LONG_PRESS_MS_DEFAULT);
	CHECK_EQ(out.config.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_DEFAULT);
	CHECK_EQ(out.config.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_DEFAULT);
	CHECK(!out.layout_changed);
	CHECK_EQ(out.page_order[0], APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(out.page_order[1], APP_SCREEN_PAGE_VU);
	CHECK_EQ(out.page_order[2], APP_SCREEN_PAGE_PET);
	CHECK_EQ(out.page_disabled_count, 0);
	CHECK(!out.has_page);
	CHECK(!out.has_language);
}

static void test_apply_config_validation(void)
{
	struct screen_config_request req;
	struct screen_config_model_update out;
	struct screen_config_model_update before;

	memset(&req, 0, sizeof(req));
	memset(&out, 0xAA, sizeof(out));
	before = out;
	req.has_long_press_ms = true;
	req.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MIN;
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(out.config_changed);
	CHECK_EQ(out.config.long_press_ms, APP_SCREEN_LONG_PRESS_MS_MIN);
	CHECK_EQ(out.config.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_DEFAULT);
	CHECK_EQ(out.config.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_DEFAULT);

	memset(&out, 0xAA, sizeof(out));
	before = out;
	req.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MIN - 1;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));
	req.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MAX + 1;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));
	req.long_press_ms = 65535U + 1U;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	memset(&req, 0, sizeof(req));
	req.has_heat_half_life_ms = true;
	req.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MAX;
	memset(&out, 0xAA, sizeof(out));
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(out.config_changed);
	CHECK_EQ(out.config.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_MAX);
	before = out;
	req.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MIN - 1;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));
	req.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MAX + 1;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	memset(&req, 0, sizeof(req));
	req.has_wpm_window_s = true;
	req.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MIN;
	memset(&out, 0xAA, sizeof(out));
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(out.config_changed);
	CHECK_EQ(out.config.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MIN);
	before = out;
	req.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MIN - 1;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));
	req.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MAX + 1;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	memset(&req, 0, sizeof(req));
	memset(&out, 0xAA, sizeof(out));
	req.has_long_press_ms = true;
	req.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MAX;
	req.has_heat_half_life_ms = true;
	req.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MIN;
	req.has_wpm_window_s = true;
	req.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MAX;
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(out.config_changed);
	CHECK_EQ(out.config.long_press_ms, APP_SCREEN_LONG_PRESS_MS_MAX);
	CHECK_EQ(out.config.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_MIN);
	CHECK_EQ(out.config.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MAX);

	/* One invalid field rejects the whole request without touching out. */
	req.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MAX + 1;
	memset(&out, 0xAA, sizeof(out));
	before = out;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));
}

static void test_apply_page_language_validation(void)
{
	struct screen_config_request req;
	struct screen_config_model_update out;
	struct screen_config_model_update before;

	memset(&req, 0, sizeof(req));
	req.has_page = true;
	req.page = 0;
	memset(&out, 0xAA, sizeof(out));
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(out.has_page);
	CHECK_EQ(out.page, 0);

	req.page = APP_SCREEN_PAGE_COUNT - 1;
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(out.has_page);
	CHECK_EQ(out.page, APP_SCREEN_PAGE_COUNT - 1);

	memset(&out, 0xAA, sizeof(out));
	before = out;
	req.page = APP_SCREEN_PAGE_COUNT;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));
	req.page = 255;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	memset(&req, 0, sizeof(req));
	req.has_language = true;
	req.language = APP_SCREEN_LANGUAGE_COUNT - 1;
	memset(&out, 0xAA, sizeof(out));
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(out.has_language);
	CHECK_EQ(out.language, APP_SCREEN_LANGUAGE_COUNT - 1);

	memset(&out, 0xAA, sizeof(out));
	before = out;
	req.language = APP_SCREEN_LANGUAGE_COUNT;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));
	req.language = 255;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	/* Requested page must be enabled in the effective layout. */
	struct screen_pages pages = default_pages;
	pages.disabled[APP_SCREEN_PAGE_VU] = 1;
	memset(&req, 0, sizeof(req));
	req.has_page = true;
	req.page = APP_SCREEN_PAGE_VU;
	memset(&out, 0xAA, sizeof(out));
	before = out;
	CHECK(!apply_request(&req, &default_config, &pages, &out));
	CHECK(update_equal(&out, &before));

	/* Supplying a new layout may re-enable the requested page. */
	req.page_disabled_count = 2;
	req.page_disabled[0] = APP_SCREEN_PAGE_FUNCTIONS;
	req.page_disabled[1] = APP_SCREEN_PAGE_PET;
	memset(&out, 0xAA, sizeof(out));
	CHECK(apply_request(&req, &default_config, &pages, &out));
	CHECK(out.layout_changed);
	CHECK_EQ(out.page_disabled_count, 2);

	/* Valid layout disables some other page, requested page remains enabled. */
	memset(&req, 0, sizeof(req));
	req.has_page = true;
	req.page = APP_SCREEN_PAGE_VU;
	req.page_disabled_count = 1;
	req.page_disabled[0] = APP_SCREEN_PAGE_PET;
	memset(&out, 0xAA, sizeof(out));
	CHECK(apply_request(&req, &default_config, &pages, &out));
	CHECK(out.layout_changed);
	CHECK(out.has_page);
	CHECK_EQ(out.page, APP_SCREEN_PAGE_VU);
	CHECK_EQ(out.page_disabled_count, 1);
	CHECK_EQ(out.page_disabled[0], APP_SCREEN_PAGE_PET);

	/* Layout disables the requested page -> rejected. */
	req.page_disabled[0] = APP_SCREEN_PAGE_VU;
	memset(&out, 0xAA, sizeof(out));
	before = out;
	CHECK(!apply_request(&req, &default_config, &pages, &out));
	CHECK(update_equal(&out, &before));
}

static void test_apply_layout(void)
{
	struct screen_config_request req;
	struct screen_config_model_update out;
	struct screen_config_model_update before;

	memset(&req, 0, sizeof(req));
	req.page_order_count = 1;
	memset(&out, 0xAA, sizeof(out));
	before = out;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	req.page_order_count = APP_SCREEN_PAGE_COUNT;
	req.page_order[0] = APP_SCREEN_PAGE_PET;
	req.page_order[1] = APP_SCREEN_PAGE_FUNCTIONS;
	req.page_order[2] = APP_SCREEN_PAGE_VU;
	memset(&out, 0xAA, sizeof(out));
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(out.layout_changed);
	CHECK_EQ(out.page_order[0], APP_SCREEN_PAGE_PET);
	CHECK_EQ(out.page_order[1], APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(out.page_order[2], APP_SCREEN_PAGE_VU);
	CHECK_EQ(out.page_disabled_count, 0);

	req.page_order_count = 0;
	req.page_disabled_count = 1;
	req.page_disabled[0] = APP_SCREEN_PAGE_FUNCTIONS;
	memset(&out, 0xAA, sizeof(out));
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(out.layout_changed);
	CHECK_EQ(out.page_order[0], APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(out.page_order[1], APP_SCREEN_PAGE_VU);
	CHECK_EQ(out.page_order[2], APP_SCREEN_PAGE_PET);
	CHECK_EQ(out.page_disabled_count, 1);
	CHECK_EQ(out.page_disabled[0], APP_SCREEN_PAGE_FUNCTIONS);

	/* Invalid layout cases. */
	memset(&req, 0, sizeof(req));
	req.page_disabled_count = APP_SCREEN_PAGE_COUNT + 1;
	memset(&out, 0xAA, sizeof(out));
	before = out;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	req.page_disabled_count = 1;
	req.page_disabled[0] = APP_SCREEN_PAGE_COUNT;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	req.page_disabled[0] = APP_SCREEN_PAGE_VU;
	req.page_disabled_count = 2;
	req.page_disabled[1] = APP_SCREEN_PAGE_VU;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	req.page_order_count = APP_SCREEN_PAGE_COUNT + 1;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	req.page_order_count = APP_SCREEN_PAGE_COUNT;
	req.page_order[0] = APP_SCREEN_PAGE_PET;
	req.page_order[1] = APP_SCREEN_PAGE_FUNCTIONS;
	req.page_order[2] = APP_SCREEN_PAGE_COUNT;
	req.page_disabled_count = 0;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	req.page_order[2] = APP_SCREEN_PAGE_PET;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));

	req.page_order[0] = APP_SCREEN_PAGE_FUNCTIONS;
	req.page_order[1] = APP_SCREEN_PAGE_VU;
	req.page_order[2] = APP_SCREEN_PAGE_PET;
	req.page_disabled_count = APP_SCREEN_PAGE_COUNT;
	req.page_disabled[0] = APP_SCREEN_PAGE_FUNCTIONS;
	req.page_disabled[1] = APP_SCREEN_PAGE_VU;
	req.page_disabled[2] = APP_SCREEN_PAGE_PET;
	CHECK(!apply_request(&req, &default_config, &default_pages, &out));
	CHECK(update_equal(&out, &before));
}

static void test_apply_combined(void)
{
	struct screen_config_request req;
	struct screen_config_model_update out;

	memset(&req, 0, sizeof(req));
	req.has_long_press_ms = true;
	req.long_press_ms = APP_SCREEN_LONG_PRESS_MS_MAX;
	req.has_heat_half_life_ms = true;
	req.heat_half_life_ms = APP_SCREEN_HEAT_HALF_LIFE_MS_MAX;
	req.has_wpm_window_s = true;
	req.wpm_window_s = APP_SCREEN_WPM_WINDOW_S_MAX;
	req.has_page = true;
	req.page = APP_SCREEN_PAGE_PET;
	req.has_language = true;
	req.language = APP_SCREEN_LANGUAGE_ZH_HANS;
	req.page_order_count = APP_SCREEN_PAGE_COUNT;
	req.page_order[0] = APP_SCREEN_PAGE_PET;
	req.page_order[1] = APP_SCREEN_PAGE_FUNCTIONS;
	req.page_order[2] = APP_SCREEN_PAGE_VU;
	req.page_disabled_count = 1;
	req.page_disabled[0] = APP_SCREEN_PAGE_FUNCTIONS;

	memset(&out, 0xAA, sizeof(out));
	CHECK(apply_request(&req, &default_config, &default_pages, &out));
	CHECK(out.config_changed);
	CHECK(out.layout_changed);
	CHECK(out.has_page);
	CHECK(out.has_language);
	CHECK_EQ(out.config.long_press_ms, APP_SCREEN_LONG_PRESS_MS_MAX);
	CHECK_EQ(out.config.heat_half_life_ms, APP_SCREEN_HEAT_HALF_LIFE_MS_MAX);
	CHECK_EQ(out.config.wpm_window_s, APP_SCREEN_WPM_WINDOW_S_MAX);
	CHECK_EQ(out.page_order[0], APP_SCREEN_PAGE_PET);
	CHECK_EQ(out.page_order[1], APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(out.page_order[2], APP_SCREEN_PAGE_VU);
	CHECK_EQ(out.page_disabled_count, 1);
	CHECK_EQ(out.page_disabled[0], APP_SCREEN_PAGE_FUNCTIONS);
	CHECK_EQ(out.page, APP_SCREEN_PAGE_PET);
	CHECK_EQ(out.language, APP_SCREEN_LANGUAGE_ZH_HANS);

	CHECK(!apply_request(NULL, &default_config, &default_pages, &out));
	CHECK(!apply_request(&req, NULL, &default_pages, &out));
	CHECK(!apply_request(&req, &default_config, NULL, &out));
	CHECK(!apply_request(&req, &default_config, &default_pages, NULL));
}

int main(void)
{
	test_clamp();
	test_config_valid();
	test_page_language_valid();
	test_decode_config();
	test_decode_page_and_language();
	test_decode_pages();
	test_effective_page();
	test_apply_noop();
	test_apply_config_validation();
	test_apply_page_language_validation();
	test_apply_layout();
	test_apply_combined();

	TEST_RETURN();
}
