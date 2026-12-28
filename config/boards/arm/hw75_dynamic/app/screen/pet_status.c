/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include "pet_status.h"
#include "pet_cat_frames.h"

#include <math.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include <app/screen_config.h>

#define PET_TICK_MS 50U
#define PET_HEAT_PER_KEY 12.0f
#define PET_HEAT_MAX 100.0f
#define PET_EXCITED_HEAT 40.0f
#define PET_SLEEP_AFTER_MS 10000
#define PET_HEART_MS 1000
#define PET_BLINK_MS 250
#define PET_RESET_GAP_MS 500

static lv_obj_t *canvas;
static lv_color_t canvas_buf[PET_CAT_WIDTH * PET_CAT_HEIGHT];
static lv_timer_t *timer;

static bool active;
static float heat;
static int64_t last_update_ms;
static int64_t last_activity_ms;
static int64_t heart_until_ms;
static int64_t blink_until_ms;
static int64_t next_blink_ms;
static int shown_frame = -1;

static atomic_t pending_keys = ATOMIC_INIT(0);
static atomic_t pet_request = ATOMIC_INIT(0);

static void pet_reset_data(void)
{
	int64_t now = k_uptime_get();

	heat = 0.0f;
	last_update_ms = now;
	last_activity_ms = now;
	heart_until_ms = 0;
	blink_until_ms = 0;
	next_blink_ms = now + 3500;
	atomic_set(&pending_keys, 0);
	atomic_set(&pet_request, 0);
}

static void pet_show_frame(int frame)
{
	if (frame == shown_frame) {
		return;
	}

	const uint8_t *bits = pet_cat_frames[frame];

	for (int y = 0; y < PET_CAT_HEIGHT; y++) {
		for (int x = 0; x < PET_CAT_WIDTH; x++) {
			uint8_t byte = bits[y * PET_CAT_STRIDE + x / 8];
			bool black = (byte & (0x80U >> (x & 7))) != 0;

			canvas_buf[y * PET_CAT_WIDTH + x] =
				black ? lv_color_black() : lv_color_white();
		}
	}

	lv_obj_invalidate(canvas);
	shown_frame = frame;
}

static void pet_timer_cb(lv_timer_t *timer_obj)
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

	if (dt > PET_RESET_GAP_MS) {
		heat = 0.0f;
	} else {
		uint32_t half_life = screen_config_heat_half_life_ms();

		if (half_life < 1) {
			half_life = 1;
		}

		heat *= exp2f(-(float)dt / (float)half_life);
	}

	last_update_ms = now;

	atomic_val_t keys = atomic_set(&pending_keys, 0);
	if (keys > 0) {
		heat += PET_HEAT_PER_KEY * (float)keys;
		if (heat > PET_HEAT_MAX) {
			heat = PET_HEAT_MAX;
		}
		last_activity_ms = now;
	}

	if (atomic_set(&pet_request, 0) != 0) {
		heart_until_ms = now + PET_HEART_MS;
		last_activity_ms = now;
	}

	int frame;

	if (now < heart_until_ms) {
		frame = ((now / 200) % 2) ? PET_FRAME_LOVE_1 : PET_FRAME_LOVE_0;
	} else if (heat >= PET_EXCITED_HEAT) {
		frame = ((now / 180) % 2) ? PET_FRAME_EXCITED_1 : PET_FRAME_EXCITED_0;
	} else if (now - last_activity_ms >= PET_SLEEP_AFTER_MS) {
		frame = ((now / 600) % 2) ? PET_FRAME_SLEEP_1 : PET_FRAME_SLEEP_0;
	} else {
		if (now >= next_blink_ms) {
			blink_until_ms = now + PET_BLINK_MS;
			next_blink_ms = now + 3500 + ((now / 1000) % 3) * 500;
		}

		if (now < blink_until_ms) {
			frame = PET_FRAME_BLINK;
		} else {
			frame = PET_FRAME_IDLE;
		}
	}

	pet_show_frame(frame);
}

void pet_status_init(lv_obj_t *parent)
{
	canvas = lv_canvas_create(parent);
	lv_obj_clear_flag(canvas, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
	lv_canvas_set_buffer(canvas, canvas_buf, PET_CAT_WIDTH, PET_CAT_HEIGHT,
			     LV_IMG_CF_TRUE_COLOR);
	lv_obj_center(canvas);

	timer = lv_timer_create(pet_timer_cb, PET_TICK_MS, NULL);
}

void pet_status_page_enter(void)
{
	active = true;
	pet_reset_data();
	shown_frame = -1;
	pet_show_frame(PET_FRAME_IDLE);
}

void pet_status_page_leave(void)
{
	active = false;
	pet_reset_data();
}

void pet_status_count_keys(uint32_t count)
{
	if (count == 0) {
		return;
	}
	atomic_add(&pending_keys, (atomic_val_t)count);
}

void pet_status_request_pet(void)
{
	atomic_set(&pet_request, 1);
}
