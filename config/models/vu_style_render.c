/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/vu_style_render.h>

#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VU_MAX(a, b) (((a) > (b)) ? (a) : (b))
#define VU_MIN(a, b) (((a) < (b)) ? (a) : (b))

enum vu_style_op {
	VU_OP_RECT_FILL = 0x01,
	VU_OP_RECT_FRAME = 0x02,
	VU_OP_HEAT_FILL = 0x03,
	VU_OP_GHOST_BAND = 0x04,
	VU_OP_SEGMENTS = 0x05,
	VU_OP_PEAK_BAR = 0x06,
	VU_OP_CHEVRON_METER = 0x07,
};

enum vu_style_pattern {
	VU_PAT_DIAG3 = 0,
	VU_PAT_HORIZ = 1,
	VU_PAT_CHECKER = 2,
	VU_PAT_VERT = 3,
	VU_PAT_DOTS = 4,
	VU_PAT_DOTS3 = 5,
	VU_PAT_DIAG3_ALT = 6,
	VU_PAT_HORIZ3 = 7,
};

/* Classic segmented bar with the left ruler, used until VIA uploads a style. */
static const uint8_t default_program[] = {
	VU_OP_RECT_FILL, 8,  0,  1, 98,
	VU_OP_RECT_FILL, 0,  96, 8, 2,
	VU_OP_RECT_FILL, 4,  89, 4, 1,
	VU_OP_RECT_FILL, 4,  79, 4, 1,
	VU_OP_RECT_FILL, 4,  69, 4, 1,
	VU_OP_RECT_FILL, 4,  59, 4, 1,
	VU_OP_RECT_FILL, 0,  48, 8, 2,
	VU_OP_RECT_FILL, 4,  39, 4, 1,
	VU_OP_RECT_FILL, 4,  29, 4, 1,
	VU_OP_RECT_FILL, 4,  19, 4, 1,
	VU_OP_RECT_FILL, 4,  9,  4, 1,
	VU_OP_RECT_FILL, 0,  0,  8, 2,
	VU_OP_SEGMENTS,  10, 0,  20, 8, 2, 10,
	VU_OP_PEAK_BAR,  10, 0,  20, 98, 2,
};

static size_t instruction_size(uint8_t op)
{
	switch (op) {
	case VU_OP_RECT_FILL:
	case VU_OP_RECT_FRAME:
	case VU_OP_HEAT_FILL:
		return 5;
	case VU_OP_GHOST_BAND:
	case VU_OP_PEAK_BAR:
		return 6;
	case VU_OP_SEGMENTS:
		return 7;
	case VU_OP_CHEVRON_METER:
		return 8;
	default:
		return 0;
	}
}

int vu_style_program_validate(const uint8_t *program, size_t len)
{
	if (program == NULL || len == 0 || len > APP_VU_STYLE_MAX_PROGRAM_SIZE) {
		return -EINVAL;
	}

	size_t pc = 0;

	while (pc < len) {
		size_t size = instruction_size(program[pc]);

		if (size == 0 || pc + size > len) {
			return -EINVAL;
		}
		pc += size;
	}

	return 0;
}

const uint8_t *vu_style_render_default_program(size_t *len)
{
	if (len != NULL) {
		*len = sizeof(default_program);
	}
	return default_program;
}

static void fb_set(uint8_t *buffer, int x, int y)
{
	if (x < 0 || x >= APP_VU_STYLE_WIDTH || y < 0 || y >= APP_VU_STYLE_HEIGHT) {
		return;
	}
	buffer[y * APP_VU_STYLE_STRIDE + (x >> 3)] |= (uint8_t)(0x80U >> (x & 7));
}

static void draw_rect_fill(uint8_t *buffer, int x, int y, int w, int h)
{
	int x0 = VU_MAX(x, 0);
	int y0 = VU_MAX(y, 0);
	int x1 = VU_MIN(x + w, APP_VU_STYLE_WIDTH);
	int y1 = VU_MIN(y + h, APP_VU_STYLE_HEIGHT);

	for (int yy = y0; yy < y1; yy++) {
		for (int xx = x0; xx < x1; xx++) {
			fb_set(buffer, xx, yy);
		}
	}
}

static void draw_rect_frame(uint8_t *buffer, int x, int y, int w, int h)
{
	if (w <= 0 || h <= 0) {
		return;
	}
	draw_rect_fill(buffer, x, y, w, 1);
	draw_rect_fill(buffer, x, y + h - 1, w, 1);
	draw_rect_fill(buffer, x, y, 1, h);
	draw_rect_fill(buffer, x + w - 1, y, 1, h);
}

static float clamp_pct(float value)
{
	if (value < 0.0f) {
		return 0.0f;
	}
	if (value > 100.0f) {
		return 100.0f;
	}
	return value;
}

static int level_px(float pct, int span)
{
	int px = (int)(pct * (float)span / 100.0f + 0.5f);

	if (px > span) {
		px = span;
	}
	return px;
}

static bool pattern_hit(uint8_t pattern, int x, int y)
{
	switch (pattern) {
	case VU_PAT_DIAG3:
		return (x + y) % 3 == 0;
	case VU_PAT_HORIZ:
		return y % 2 == 0;
	case VU_PAT_CHECKER:
		return (x + y) % 2 == 0;
	case VU_PAT_VERT:
		return x % 2 == 0;
	case VU_PAT_DOTS:
		return x % 2 == 0 && y % 2 == 0;
	case VU_PAT_DOTS3:
		return x % 3 == 0 && y % 3 == 0;
	case VU_PAT_DIAG3_ALT:
		return (x + y * 2) % 3 == 0;
	case VU_PAT_HORIZ3:
		return y % 3 == 0;
	default:
		return false;
	}
}

static void draw_heat_fill(uint8_t *buffer, int x, int y, int w, int h, float heat)
{
	int fill_h = level_px(heat, h);

	draw_rect_fill(buffer, x, y + h - fill_h, w, fill_h);
}

static void draw_ghost_band(uint8_t *buffer, int x, int y, int w, int h, uint8_t pattern,
			    float heat, float peak)
{
	int fill_top = y + h - level_px(heat, h);
	int peak_top = y + h - level_px(peak, h);
	int y0 = VU_MAX(peak_top, 0);
	int y1 = VU_MIN(fill_top, APP_VU_STYLE_HEIGHT);
	int x0 = VU_MAX(x, 0);
	int x1 = VU_MIN(x + w, APP_VU_STYLE_WIDTH);

	for (int yy = y0; yy < y1; yy++) {
		for (int xx = x0; xx < x1; xx++) {
			if (pattern_hit(pattern, xx, yy)) {
				fb_set(buffer, xx, yy);
			}
		}
	}
}

static void draw_segments(uint8_t *buffer, int x, int y, int w, int h, int gap, int count,
			  float heat)
{
	if (count <= 0) {
		return;
	}

	int lit = (int)(heat / (100.0f / (float)count));

	if (lit < 0) {
		lit = 0;
	}
	if (lit > count) {
		lit = count;
	}

	for (int i = 0; i < count; i++) {
		int sy = y + (count - 1 - i) * (h + gap);

		if (i < lit) {
			draw_rect_fill(buffer, x, sy, w, h);
		} else {
			draw_rect_frame(buffer, x, sy, w, h);
		}
	}
}

static void draw_peak_bar(uint8_t *buffer, int x, int y, int w, int h, int thickness,
			  float peak)
{
	if (peak < 0.5f || thickness <= 0) {
		return;
	}

	int travel = h - thickness;

	if (travel < 0) {
		travel = 0;
	}
	int top = y + travel - (int)(peak * (float)travel / 100.0f + 0.5f);

	draw_rect_fill(buffer, x, top, w, thickness);
}

static int round_style_px(float v)
{
	return (int)(v + (v >= 0.0f ? 0.5f : -0.5f));
}

static void draw_style_line(uint8_t *buffer, int x0, int y0, int x1, int y1, int thick)
{
	int dx = x1 > x0 ? x1 - x0 : x0 - x1;
	int dy = -(y1 > y0 ? y1 - y0 : y0 - y1);
	int sx = x0 < x1 ? 1 : -1;
	int sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;

	while (true) {
		for (int d = 0; d < thick; d++) {
			fb_set(buffer, x0 + d, y0);
		}
		if (x0 == x1 && y0 == y1) {
			break;
		}
		int e2 = 2 * err;

		if (e2 >= dy) {
			err += dy;
			x0 += sx;
		}
		if (e2 <= dx) {
			err += dx;
			y0 += sy;
		}
	}
}

struct vu_chevron_geom {
	float vx;
	float vy;
	float len;
	float d1;
	float d2;
	float ux[2];
	float uy[2];
	float nx[2];
	float ny[2];
};

static bool vu_chevron_geom_init(struct vu_chevron_geom *g, int x, int y, int dx, int dy,
				 int offset10, int width10)
{
	float fdx = (float)dx;
	float fdy = (float)dy;
	float len = sqrtf(fdx * fdx + fdy * fdy);

	if (len <= 0.0f || width10 <= 0) {
		return false;
	}

	float inv = 1.0f / len;

	g->vx = (float)x;
	g->vy = (float)y;
	g->len = len;
	g->d1 = (float)offset10 / 10.0f;
	g->d2 = g->d1 + (float)width10 / 10.0f;
	g->ux[0] = fdx * inv;
	g->uy[0] = -fdy * inv;
	g->nx[0] = fdy * inv;
	g->ny[0] = fdx * inv;
	g->ux[1] = fdx * inv;
	g->uy[1] = fdy * inv;
	g->nx[1] = fdy * inv;
	g->ny[1] = -fdx * inv;
	return true;
}

static bool vu_chevron_pixel_inside(const struct vu_chevron_geom *g, int x, int y,
				    float *t_min)
{
	if (x < 0 || x >= APP_VU_STYLE_WIDTH || y < 0 || y >= APP_VU_STYLE_HEIGHT) {
		return false;
	}

	float qx = (float)x + 0.5f - g->vx;
	float qy = (float)y + 0.5f - g->vy;
	bool hit = false;
	float best = 0.0f;

	for (int arm = 0; arm < 2; arm++) {
		float t = qx * g->ux[arm] + qy * g->uy[arm];

		if (t < 0.0f || t > g->len) {
			continue;
		}
		float s = qx * g->nx[arm] + qy * g->ny[arm];

		if (s < g->d1 || s > g->d2) {
			continue;
		}
		if (!hit || t < best) {
			best = t;
		}
		hit = true;
	}

	if (hit && t_min != NULL) {
		*t_min = best;
	}
	return hit;
}

static void draw_chevron_meter(uint8_t *buffer, int x, int y, int dx, int dy,
			       int offset10, int width10, uint8_t pattern, float heat,
			       float peak)
{
	struct vu_chevron_geom g;

	if (!vu_chevron_geom_init(&g, x, y, dx, dy, offset10, width10)) {
		return;
	}
	if (heat < 0.0f) {
		heat = 0.0f;
	}
	if (heat > 100.0f) {
		heat = 100.0f;
	}
	if (peak < heat) {
		peak = heat;
	}
	if (peak > 100.0f) {
		peak = 100.0f;
	}

	draw_style_line(buffer, x, y, x + dx, y - dy, 1);
	draw_style_line(buffer, x, y, x + dx, y + dy, 1);

	float heat_len = g.len * heat / 100.0f;
	float peak_len = g.len * peak / 100.0f;

	for (int py = 0; py < APP_VU_STYLE_HEIGHT; py++) {
		for (int px = 0; px < APP_VU_STYLE_WIDTH; px++) {
			float t_min;

			if (!vu_chevron_pixel_inside(&g, px, py, &t_min)) {
				continue;
			}

			bool edge = !vu_chevron_pixel_inside(&g, px - 1, py, NULL) ||
				    !vu_chevron_pixel_inside(&g, px + 1, py, NULL) ||
				    !vu_chevron_pixel_inside(&g, px, py - 1, NULL) ||
				    !vu_chevron_pixel_inside(&g, px, py + 1, NULL);

			if (edge) {
				fb_set(buffer, px, py);
			}
			if (t_min <= heat_len) {
				fb_set(buffer, px, py);
			} else if (t_min <= peak_len && pattern_hit(pattern, px, py)) {
				fb_set(buffer, px, py);
			}
		}
	}

	if (peak >= 0.5f) {
		for (int arm = 0; arm < 2; arm++) {
			float x0 = g.vx + g.ux[arm] * peak_len +
				   g.nx[arm] * (g.d1 + 0.4f);
			float y0 = g.vy + g.uy[arm] * peak_len +
				   g.ny[arm] * (g.d1 + 0.4f);
			float x1 = g.vx + g.ux[arm] * peak_len +
				   g.nx[arm] * (g.d2 - 0.4f);
			float y1 = g.vy + g.uy[arm] * peak_len +
				   g.ny[arm] * (g.d2 - 0.4f);

			draw_style_line(buffer, round_style_px(x0), round_style_px(y0),
					round_style_px(x1), round_style_px(y1), 2);
		}
	}
}

void vu_style_render_program(uint8_t *buffer, const uint8_t *program, size_t len, float heat,
			     float peak)
{
	size_t pc = 0;

	heat = clamp_pct(heat);
	peak = clamp_pct(peak);

	while (pc < len) {
		const uint8_t *p = &program[pc + 1];

		switch (program[pc]) {
		case VU_OP_RECT_FILL:
			draw_rect_fill(buffer, p[0], p[1], p[2], p[3]);
			pc += 5;
			break;
		case VU_OP_RECT_FRAME:
			draw_rect_frame(buffer, p[0], p[1], p[2], p[3]);
			pc += 5;
			break;
		case VU_OP_HEAT_FILL:
			draw_heat_fill(buffer, p[0], p[1], p[2], p[3], heat);
			pc += 5;
			break;
		case VU_OP_GHOST_BAND:
			draw_ghost_band(buffer, p[0], p[1], p[2], p[3], p[4], heat, peak);
			pc += 6;
			break;
		case VU_OP_SEGMENTS:
			draw_segments(buffer, p[0], p[1], p[2], p[3], p[4], p[5], heat);
			pc += 7;
			break;
		case VU_OP_PEAK_BAR:
			draw_peak_bar(buffer, p[0], p[1], p[2], p[3], p[4], peak);
			pc += 6;
			break;
		case VU_OP_CHEVRON_METER:
			draw_chevron_meter(buffer, p[0], p[1], p[2], p[3], p[4], p[5],
					   p[6], heat, peak);
			pc += 8;
			break;
		default:
			return;
		}
	}
}
