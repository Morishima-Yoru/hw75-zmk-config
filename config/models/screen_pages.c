/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_pages.h>

#include <errno.h>
#include <stddef.h>
#include <string.h>

static const struct screen_pages default_pages = {
	.order = { APP_SCREEN_PAGE_FUNCTIONS, APP_SCREEN_PAGE_VU, APP_SCREEN_PAGE_PET },
	.disabled = { 0 },
};

void screen_pages_default(struct screen_pages *out)
{
	if (out == NULL) {
		return;
	}

	*out = default_pages;
}

bool screen_pages_valid(const struct screen_pages *pages)
{
	uint32_t seen = 0;
	uint8_t disabled_count = 0;

	if (pages == NULL) {
		return false;
	}

	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		uint8_t page = pages->order[i];

		if (page >= APP_SCREEN_PAGE_COUNT || (seen & (1U << page)) != 0) {
			return false;
		}
		seen |= (1U << page);
	}

	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		if (pages->disabled[i] > 1) {
			return false;
		}
		disabled_count += pages->disabled[i];
	}

	return disabled_count < APP_SCREEN_PAGE_COUNT;
}

int screen_pages_build(const uint8_t *order, uint8_t order_count, const uint8_t *disabled,
		       uint8_t disabled_count, struct screen_pages *out)
{
	struct screen_pages next;

	if (order == NULL || order_count != APP_SCREEN_PAGE_COUNT ||
	    disabled_count > APP_SCREEN_PAGE_COUNT ||
	    (disabled_count > 0 && disabled == NULL) || out == NULL) {
		return -EINVAL;
	}

	memset(&next, 0, sizeof(next));
	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		if (order[i] >= APP_SCREEN_PAGE_COUNT) {
			return -EINVAL;
		}
		next.order[i] = order[i];
	}

	for (uint8_t i = 0; i < disabled_count; i++) {
		uint8_t page = disabled[i];

		if (page >= APP_SCREEN_PAGE_COUNT || next.disabled[page]) {
			return -EINVAL;
		}
		next.disabled[page] = 1;
	}

	if (!screen_pages_valid(&next)) {
		return -EINVAL;
	}

	*out = next;
	return 0;
}

bool screen_pages_is_enabled(const struct screen_pages *pages, uint8_t page)
{
	if (pages == NULL || page >= APP_SCREEN_PAGE_COUNT) {
		return false;
	}

	return !pages->disabled[page];
}

uint8_t screen_pages_first_enabled(const struct screen_pages *pages)
{
	if (pages == NULL) {
		return APP_SCREEN_PAGE_FUNCTIONS;
	}

	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		uint8_t page = pages->order[i];

		if (page < APP_SCREEN_PAGE_COUNT && !pages->disabled[page]) {
			return page;
		}
	}

	return APP_SCREEN_PAGE_FUNCTIONS;
}

uint8_t screen_pages_resolve(const struct screen_pages *pages, uint8_t desired)
{
	if (pages == NULL) {
		return APP_SCREEN_PAGE_FUNCTIONS;
	}

	if (screen_pages_is_enabled(pages, desired)) {
		return desired;
	}

	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		uint8_t page = pages->order[i];

		if (screen_pages_is_enabled(pages, page)) {
			return page;
		}
	}

	return APP_SCREEN_PAGE_FUNCTIONS;
}

bool screen_pages_step(const struct screen_pages *pages, uint8_t current, int8_t direction,
		       uint8_t *out_next)
{
	int16_t current_pos = -1;
	int16_t first_enabled_pos = -1;
	uint8_t enabled_count = 0;

	if (pages == NULL || out_next == NULL || (direction != 1 && direction != -1)) {
		return false;
	}

	for (uint8_t i = 0; i < APP_SCREEN_PAGE_COUNT; i++) {
		uint8_t page = pages->order[i];

		if (!screen_pages_is_enabled(pages, page)) {
			continue;
		}
		if (first_enabled_pos < 0) {
			first_enabled_pos = (int16_t)i;
		}
		if (page == current) {
			current_pos = (int16_t)i;
		}
		enabled_count++;
	}

	if (enabled_count == 0 || first_enabled_pos < 0) {
		return false;
	}

	if (current_pos < 0) {
		*out_next = pages->order[first_enabled_pos];
		return true;
	}

	if (enabled_count == 1) {
		*out_next = current;
		return true;
	}

	for (uint8_t offset = 1; offset <= APP_SCREEN_PAGE_COUNT; offset++) {
		int16_t index = (int16_t)((current_pos + direction * (int16_t)offset +
					   APP_SCREEN_PAGE_COUNT * 2) %
					  APP_SCREEN_PAGE_COUNT);
		uint8_t candidate = pages->order[index];

		if (screen_pages_is_enabled(pages, candidate)) {
			*out_next = candidate;
			return true;
		}
	}

	return false;
}
