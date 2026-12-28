/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

/*
 * VU style programs are compact bytecode sequences uploaded from the host (VIA)
 * and stored in settings. The firmware only carries a generic interpreter and a
 * small built-in fallback program.
 *
 * Instruction encoding (all operands are unsigned bytes):
 *   0x01 RECT_FILL  x, y, w, h
 *   0x02 RECT_FRAME x, y, w, h
 *   0x03 HEAT_FILL  x, y, w, h
 *   0x04 GHOST_BAND x, y, w, h, pattern
 *   0x05 SEGMENTS   x, y, w, h, gap, count
 *   0x06 PEAK_BAR   x, y, w, h, thickness
 *   0x07 CHEVRON_METER x, y, dx, dy, offset10, width10, pattern
 *        Full-bleed "<" gauge: 1px frame from (x,y) to (x+dx,y-dy)/(x+dx,y+dy),
 *        plus an inner meter band offset10..offset10+width10 px inside it.
 *        The band fills solid from the vertex to heat, pattern-ghosts to peak.
 *
 * Canvas coordinates are 32x98, origin at the top-left. "heat" and "peak" are
 * percentages (0..100) supplied by the VU meter.
 */

#define APP_VU_STYLE_ID_DEFAULT 1U
#define APP_VU_STYLE_MAX_PROGRAM_SIZE 160U
#define APP_VU_STYLE_WIDTH 32
#define APP_VU_STYLE_HEIGHT 98
#define APP_VU_STYLE_STRIDE (APP_VU_STYLE_WIDTH / 8)
#define APP_VU_STYLE_BUFFER_SIZE (APP_VU_STYLE_STRIDE * APP_VU_STYLE_HEIGHT)

uint32_t vu_style_id(void);

/* Validates and stores a program in RAM and settings. Returns 0 on success. */
int vu_style_set(uint32_t id, const uint8_t *program, size_t len);

/* Renders the active style into a 1-bit buffer (set bit = ink). */
void vu_style_render(uint8_t *buffer, float heat, float peak);
