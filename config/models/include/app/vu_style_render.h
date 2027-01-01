/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include <app/vu_style.h>

/* Validates a bytecode program against the instruction size table. */
int vu_style_program_validate(const uint8_t *program, size_t len);

/* Returns the built-in fallback program and writes its length when len is set. */
const uint8_t *vu_style_render_default_program(size_t *len);

/* Renders a (validated) program into a 1-bit buffer using heat/peak percentages. */
void vu_style_render_program(uint8_t *buffer, const uint8_t *program, size_t len, float heat,
			     float peak);
