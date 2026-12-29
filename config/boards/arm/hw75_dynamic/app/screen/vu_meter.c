/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/vu_meter.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include <app/screen_config.h>
#include <app/vu_style.h>
#include <zmk/display.h>

#define VU_TICK_MS 50U
#define VU_BUCKET_MS 50U
#define VU_BUCKETS_PER_SEC (1000U / VU_BUCKET_MS)
#define VU_MAX_BUCKETS (APP_SCREEN_WPM_WINDOW_S_MAX * VU_BUCKETS_PER_SEC)
#define VU_HEAT_PER_KEY 12.0f
#define VU_HEAT_MAX 100.0f
#define VU_RESET_GAP_MS 500

static lv_obj_t *gauge_obj;
static lv_obj_t *wpm_label;
static lv_timer_t *timer;
static uint8_t style_fb[APP_VU_STYLE_BUFFER_SIZE];
static uint8_t prev_fb[APP_VU_STYLE_BUFFER_SIZE];
static bool fb_shown;

static bool active;
static float heat;
static float peak;
static int64_t last_update_ms;

static uint16_t buckets[VU_MAX_BUCKETS];
static uint32_t last_bucket_tick;
static bool bucket_started;

static atomic_t pending_keys = ATOMIC_INIT(0);
static atomic_t clear_peak_request = ATOMIC_INIT(0);
static atomic_t style_dirty = ATOMIC_INIT(0);

static int16_t shown_heat = -1;
static int16_t shown_peak = -1;
static int shown_wpm = -1;

static void vu_render(bool force);

static void vu_style_refresh_work_cb(struct k_work *work)
{
	ARG_UNUSED(work);

	if (!active || atomic_set(&style_dirty, 0) == 0) {
		return;
	}

	vu_render(true);
}

K_WORK_DEFINE(vu_style_refresh_work, vu_style_refresh_work_cb);

static void vu_reset_data(void)
{
	heat = 0.0f;
	peak = 0.0f;
	memset(buckets, 0, sizeof(buckets));
	last_bucket_tick = 0;
	bucket_started = false;
	last_update_ms = k_uptime_get();
	atomic_set(&pending_keys, 0);
	atomic_set(&clear_peak_request, 0);
}

/*
 * The display is a 100 kHz I2C SSD1306, so flushing the whole 32x98 gauge costs
 * tens of milliseconds and looks like a sweep across the panel. Only invalidate
 * row bands whose pixels actually changed; a heat/peak move usually touches
 * 1-2 logical rows (a few physical columns).
 */
static void vu_gauge_invalidate(bool full)
{
	lv_area_t coords;

	lv_obj_get_coords(gauge_obj, &coords);

	if (full || !fb_shown) {
		lv_obj_invalidate(gauge_obj);
	} else {
		int y = 0;

		while (y < APP_VU_STYLE_HEIGHT) {
			if (memcmp(&style_fb[y * APP_VU_STYLE_STRIDE],
				   &prev_fb[y * APP_VU_STYLE_STRIDE],
				   APP_VU_STYLE_STRIDE) == 0) {
				y++;
				continue;
			}

			int y0 = y;
			int min_x = APP_VU_STYLE_WIDTH;
			int max_x = -1;

			while (y < APP_VU_STYLE_HEIGHT) {
				const uint8_t *row = &style_fb[y * APP_VU_STYLE_STRIDE];
				const uint8_t *old = &prev_fb[y * APP_VU_STYLE_STRIDE];
				bool dirty = false;

				for (int b = 0; b < APP_VU_STYLE_STRIDE; b++) {
					uint8_t diff = row[b] ^ old[b];

					if (diff == 0) {
						continue;
					}
					dirty = true;
					for (int bit = 0; bit < 8; bit++) {
						if ((diff & (0x80U >> bit)) == 0) {
							continue;
						}
						int x = b * 8 + bit;

						if (x < min_x) {
							min_x = x;
						}
						if (x > max_x) {
							max_x = x;
						}
					}
				}
				if (!dirty) {
					break;
				}
				y++;
			}

			lv_area_t area = {
				.x1 = coords.x1 + min_x,
				.y1 = coords.y1 + y0,
				.x2 = coords.x1 + max_x,
				.y2 = coords.y1 + y - 1,
			};

			lv_obj_invalidate_area(gauge_obj, &area);
		}
	}

	memcpy(prev_fb, style_fb, sizeof(prev_fb));
	fb_shown = true;
}

static void vu_render(bool force)
{
	int heat_q = (int)(heat + 0.5f);
	int peak_q = (int)(peak + 0.5f);

	if (force || heat_q != shown_heat || peak_q != shown_peak) {
		memset(style_fb, 0, sizeof(style_fb));
		vu_style_render(style_fb, heat, peak);
		vu_gauge_invalidate(force);
		shown_heat = (int16_t)heat_q;
		shown_peak = (int16_t)peak_q;
	}

	uint32_t window_s = screen_config_wpm_window_s();
	uint32_t slots = window_s * VU_BUCKETS_PER_SEC;
	uint32_t sum = 0;

	if (slots > VU_MAX_BUCKETS) {
		slots = VU_MAX_BUCKETS;
	}

	for (uint32_t i = 0; i < slots; i++) {
		sum += buckets[(last_bucket_tick + VU_MAX_BUCKETS - i) % VU_MAX_BUCKETS];
	}

	int wpm = (int)((sum * 12U + window_s / 2U) / window_s);

	if (force || wpm != shown_wpm) {
		char text[8];

		snprintf(text, sizeof(text), "%d", wpm);
		lv_label_set_text(wpm_label, text);
		shown_wpm = wpm;
	}
}

static void vu_advance_buckets(uint32_t now)
{
	uint32_t tick = (uint32_t)(now / VU_BUCKET_MS);

	if (!bucket_started) {
		memset(buckets, 0, sizeof(buckets));
		last_bucket_tick = tick;
		bucket_started = true;
		return;
	}

	uint32_t delta = tick - last_bucket_tick;
	if (delta > VU_MAX_BUCKETS) {
		delta = VU_MAX_BUCKETS;
	}

	for (uint32_t i = 0; i < delta; i++) {
		last_bucket_tick++;
		buckets[last_bucket_tick % VU_MAX_BUCKETS] = 0;
	}
}

static void vu_timer_cb(lv_timer_t *timer_obj)
{
	ARG_UNUSED(timer_obj);

	if (!active) {
		return;
	}

	int64_t now = k_uptime_get();
	int64_t dt = now - last_update_ms;

	if (dt <= 0) {
		return;
	}

	if (dt > VU_RESET_GAP_MS) {
		heat = 0.0f;
		peak = 0.0f;
		memset(buckets, 0, sizeof(buckets));
		last_bucket_tick = 0;
		bucket_started = false;
	} else {
		uint32_t half_life = screen_config_heat_half_life_ms();

		if (half_life < 1) {
			half_life = 1;
		}

		heat *= exp2f(-(float)dt / (float)half_life);
		peak *= exp2f(-(float)dt / (float)(half_life * 2U));
	}

	last_update_ms = now;
	vu_advance_buckets((uint32_t)now);

	atomic_val_t keys = atomic_set(&pending_keys, 0);

	if (keys > 0) {
		heat += VU_HEAT_PER_KEY * (float)keys;
		if (heat > VU_HEAT_MAX) {
			heat = VU_HEAT_MAX;
		}
		if (heat > peak) {
			peak = heat;
		}

		uint32_t slot = last_bucket_tick % VU_MAX_BUCKETS;
		uint32_t next = buckets[slot] + (uint32_t)keys;

		buckets[slot] = (uint16_t)(next > UINT16_MAX ? UINT16_MAX : next);
	}

	if (heat < 0.01f) {
		heat = 0.0f;
	}
	if (peak > VU_HEAT_MAX) {
		peak = VU_HEAT_MAX;
	}

	if (atomic_set(&clear_peak_request, 0) != 0) {
		peak = heat;
	}

	if (peak < heat) {
		peak = heat;
	}

	bool style_changed = atomic_set(&style_dirty, 0) != 0;

	vu_render(style_changed);
}

static void vu_gauge_draw_cb(lv_event_t *e)
{
	lv_obj_t *obj = lv_event_get_target(e);
	lv_draw_ctx_t *draw_ctx = lv_event_get_draw_ctx(e);
	lv_area_t coords;

	lv_obj_get_coords(obj, &coords);

	lv_draw_rect_dsc_t dsc;

	lv_draw_rect_dsc_init(&dsc);
	dsc.bg_color = lv_color_black();
	dsc.bg_opa = LV_OPA_COVER;

	const lv_area_t *clip = draw_ctx->clip_area;
	int y_start = MAX(clip->y1 - coords.y1, 0);
	int y_end = MIN(clip->y2 - coords.y1, APP_VU_STYLE_HEIGHT - 1);
	int x_start = MAX(clip->x1 - coords.x1, 0);
	int x_end = MIN(clip->x2 - coords.x1, APP_VU_STYLE_WIDTH - 1);

	/*
	 * Draw horizontal ink runs directly from the 1-bit buffer. The built-in
	 * image decoder was far too slow here, and a full-area flush on the slow
	 * I2C panel looked like a sweep across the gauge.
	 */
	for (int y = y_start; y <= y_end; y++) {
		const uint8_t *row = &style_fb[y * APP_VU_STYLE_STRIDE];
		int x = x_start;

		while (x <= x_end) {
			if ((row[x >> 3] & (0x80U >> (x & 7))) == 0) {
				x++;
				continue;
			}

			int start = x;

			while (x <= x_end && (row[x >> 3] & (0x80U >> (x & 7))) != 0) {
				x++;
			}

			lv_area_t area = {
				.x1 = coords.x1 + start,
				.y1 = coords.y1 + y,
				.x2 = coords.x1 + x - 1,
				.y2 = coords.y1 + y,
			};

			lv_draw_rect(draw_ctx, &dsc, &area);
		}
	}
}

void vu_meter_init(lv_obj_t *parent)
{
	gauge_obj = lv_obj_create(parent);
	lv_obj_set_size(gauge_obj, APP_VU_STYLE_WIDTH, APP_VU_STYLE_HEIGHT);
	lv_obj_set_pos(gauge_obj, 0, 0);
	lv_obj_clear_flag(gauge_obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
	lv_obj_set_style_pad_all(gauge_obj, 0, LV_PART_MAIN);
	lv_obj_set_style_border_width(gauge_obj, 0, LV_PART_MAIN);
	lv_obj_set_style_radius(gauge_obj, 0, LV_PART_MAIN);
	lv_obj_set_style_bg_opa(gauge_obj, LV_OPA_TRANSP, LV_PART_MAIN);
	lv_obj_add_event_cb(gauge_obj, vu_gauge_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

	wpm_label = lv_label_create(parent);
	lv_obj_set_width(wpm_label, APP_VU_STYLE_WIDTH);
	lv_obj_set_pos(wpm_label, 0, APP_VU_STYLE_HEIGHT);
	lv_obj_set_style_text_font(wpm_label, &lv_font_montserrat_14, LV_PART_MAIN);
	lv_obj_set_style_text_color(wpm_label, lv_color_black(), LV_PART_MAIN);
	lv_obj_set_style_text_align(wpm_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
	lv_label_set_text(wpm_label, "0");

	lv_obj_t *unit = lv_label_create(parent);
	lv_obj_set_width(unit, 32);
	lv_obj_set_pos(unit, 0, APP_VU_STYLE_HEIGHT + 16);
	lv_obj_set_style_text_font(unit, &lv_font_montserrat_10, LV_PART_MAIN);
	lv_obj_set_style_text_color(unit, lv_color_black(), LV_PART_MAIN);
	lv_obj_set_style_text_align(unit, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
	lv_label_set_text(unit, "WPM");

	timer = lv_timer_create(vu_timer_cb, VU_TICK_MS, NULL);
}

void vu_meter_page_enter(void)
{
	active = true;
	vu_reset_data();
	shown_heat = -1;
	shown_peak = -1;
	shown_wpm = -1;
	atomic_set(&style_dirty, 0);
	vu_render(true);
}

void vu_meter_page_leave(void)
{
	active = false;
	vu_reset_data();
}

void vu_meter_count_keys(uint32_t count)
{
	if (count == 0) {
		return;
	}
	atomic_add(&pending_keys, (atomic_val_t)count);
}

void vu_meter_request_clear_peak(void)
{
	atomic_set(&clear_peak_request, 1);
}

void vu_meter_on_style_changed(void)
{
	atomic_set(&style_dirty, 1);

	if (zmk_display_is_initialized()) {
		k_work_submit_to_queue(zmk_display_work_q(), &vu_style_refresh_work);
	}
}
