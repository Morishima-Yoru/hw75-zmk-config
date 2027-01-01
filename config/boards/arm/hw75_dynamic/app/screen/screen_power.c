/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_power.h>
#include <app/screen_power_model.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/sensor_event.h>

static const struct device *display_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));

static struct k_spinlock state_lock;
static struct screen_power_model model;

static void idle_timer_cb(struct k_work *work);
static void blank_work_cb(struct k_work *work);
static void wake_work_cb(struct k_work *work);

K_WORK_DELAYABLE_DEFINE(idle_timer, idle_timer_cb);
K_WORK_DEFINE(blank_work, blank_work_cb);
K_WORK_DEFINE(wake_work, wake_work_cb);

static void idle_timer_cb(struct k_work *work)
{
	ARG_UNUSED(work);

	k_work_submit_to_queue(zmk_display_work_q(), &blank_work);
}

static void blank_work_cb(struct k_work *work)
{
	ARG_UNUSED(work);

	k_spinlock_key_t key = k_spin_lock(&state_lock);
	bool should_blank = screen_power_model_take_blank(&model, k_uptime_get());
	k_spin_unlock(&state_lock, key);

	if (should_blank) {
		int err = display_blanking_on(display_dev);

		if (err < 0) {
			LOG_ERR("Failed to blank display: %d", err);
		}
	}
}

static void wake_work_cb(struct k_work *work)
{
	ARG_UNUSED(work);

	k_spinlock_key_t key = k_spin_lock(&state_lock);
	bool should_wake = screen_power_model_take_wake(&model);
	k_spin_unlock(&state_lock, key);

	if (should_wake) {
		int err = display_blanking_off(display_dev);

		if (err < 0) {
			LOG_ERR("Failed to wake display: %d", err);
		}
	}
}

void screen_power_init(void)
{
	if (!device_is_ready(display_dev)) {
		LOG_ERR("Display device not ready");
		return;
	}

	k_spinlock_key_t key = k_spin_lock(&state_lock);
	bool started = screen_power_model_init(&model, k_uptime_get());
	k_spin_unlock(&state_lock, key);

	if (!started) {
		return;
	}

	k_work_reschedule(&idle_timer, K_MSEC(SCREEN_POWER_MODEL_IDLE_TIMEOUT_MS));
}

void screen_power_note_activity(void)
{
	bool wake = false;
	k_spinlock_key_t key = k_spin_lock(&state_lock);
	bool recorded = screen_power_model_note_activity(&model, k_uptime_get(), &wake);
	k_spin_unlock(&state_lock, key);

	if (!recorded) {
		return;
	}

	k_work_reschedule(&idle_timer, K_MSEC(SCREEN_POWER_MODEL_IDLE_TIMEOUT_MS));

	if (wake) {
		k_work_submit_to_queue(zmk_display_work_q(), &wake_work);
	}
}

static int screen_power_event_listener(const zmk_event_t *eh)
{
	const struct zmk_position_state_changed *pos_ev = as_zmk_position_state_changed(eh);

	if (pos_ev != NULL) {
		if (pos_ev->state) {
			screen_power_note_activity();
		}
		return ZMK_EV_EVENT_BUBBLE;
	}

	const struct zmk_sensor_event *sensor_ev = as_zmk_sensor_event(eh);

	if (sensor_ev != NULL) {
		screen_power_note_activity();
	}

	return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(screen_power, screen_power_event_listener);
ZMK_SUBSCRIPTION(screen_power, zmk_position_state_changed);
ZMK_SUBSCRIPTION(screen_power, zmk_sensor_event);
