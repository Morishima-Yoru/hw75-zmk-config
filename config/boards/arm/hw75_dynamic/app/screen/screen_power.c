/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/screen_power.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/sensor_event.h>

#define SCREEN_POWER_IDLE_TIMEOUT_MS (2ULL * 60ULL * 60ULL * 1000ULL)

static const struct device *display_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));

static struct k_spinlock state_lock;
static bool initialized;
static bool blanked;
static int64_t last_activity_ms;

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

	bool should_blank = false;
	k_spinlock_key_t key = k_spin_lock(&state_lock);

	if (initialized && !blanked &&
	    k_uptime_get() - last_activity_ms >= SCREEN_POWER_IDLE_TIMEOUT_MS) {
		blanked = true;
		should_blank = true;
	}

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

	bool should_wake = false;
	k_spinlock_key_t key = k_spin_lock(&state_lock);

	if (initialized && blanked) {
		blanked = false;
		should_wake = true;
	}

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

	if (initialized) {
		k_spin_unlock(&state_lock, key);
		return;
	}

	initialized = true;
	blanked = false;
	last_activity_ms = k_uptime_get();

	k_spin_unlock(&state_lock, key);

	k_work_reschedule(&idle_timer, K_MSEC(SCREEN_POWER_IDLE_TIMEOUT_MS));
}

void screen_power_note_activity(void)
{
	k_spinlock_key_t key = k_spin_lock(&state_lock);

	if (!initialized) {
		k_spin_unlock(&state_lock, key);
		return;
	}

	last_activity_ms = k_uptime_get();
	bool wake = blanked;

	k_spin_unlock(&state_lock, key);

	k_work_reschedule(&idle_timer, K_MSEC(SCREEN_POWER_IDLE_TIMEOUT_MS));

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
