/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <app/screen_config.h>

struct screen_pages {
	uint8_t order[APP_SCREEN_PAGE_COUNT];
	uint8_t disabled[APP_SCREEN_PAGE_COUNT];
};

void screen_pages_default(struct screen_pages *out);

int screen_pages_build(const uint8_t *order, uint8_t order_count, const uint8_t *disabled,
		       uint8_t disabled_count, struct screen_pages *out);
bool screen_pages_valid(const struct screen_pages *pages);

bool screen_pages_is_enabled(const struct screen_pages *pages, uint8_t page);
uint8_t screen_pages_first_enabled(const struct screen_pages *pages);
uint8_t screen_pages_resolve(const struct screen_pages *pages, uint8_t desired);

/*
 * Select the neighboring enabled page in the configured order.
 * Returns true and writes the selected page to out_next when at least one page
 * is enabled. A page other than current is selected unless current is the only
 * enabled page, in which case out_next equals current. Returns false if no page
 * is enabled or the direction is not 1 or -1.
 */
bool screen_pages_step(const struct screen_pages *pages, uint8_t current, int8_t direction,
		       uint8_t *out_next);
