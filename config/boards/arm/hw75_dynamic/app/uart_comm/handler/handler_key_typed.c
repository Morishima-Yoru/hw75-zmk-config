/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include "handler.h"

#include <app/screen_app.h>

bool handle_key_typed(const uart_comm_MessageK2D *k2d)
{
	const uint32_t count = k2d->payload.key_typed.count;

	if (count > 0) {
		screen_app_handle_key_typed(count);
	}

	return true;
}
