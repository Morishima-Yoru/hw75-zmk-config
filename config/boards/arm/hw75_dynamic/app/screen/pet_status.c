/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include "pet_status.h"
#include "pet_cat_frames.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include <app/pet_model.h>
#include <app/screen_config.h>

#define PET_TICK_MS 50U

static lv_obj_t *canvas;
static lv_color_t canvas_buf[PET_CAT_WIDTH * PET_CAT_HEIGHT];
static lv_timer_t *timer;

static bool active;
static struct pet_model model;
static int shown_frame = -1;

static atomic_t pending_keys = ATOMIC_INIT(0);
static atomic_t pet_request = ATOMIC_INIT(0);

static void pet_reset_data(void)
{
	pet_model_reset(&model, k_uptime_get());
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

	if (now <= pet_model_last_update_ms(&model)) {
		return;
	}

	atomic_val_t pending = atomic_set(&pending_keys, 0);
	uint32_t keys = pending > 0 ? (uint32_t)pending : 0U;
	bool pet = atomic_set(&pet_request, 0) != 0;

	int frame = pet_model_tick(&model, now, screen_config_heat_half_life_ms(), keys, pet);

	if (frame >= 0) {
		pet_show_frame(frame);
	}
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
