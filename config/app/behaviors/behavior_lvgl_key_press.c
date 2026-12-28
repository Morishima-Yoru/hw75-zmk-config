/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_behavior_lvgl_key_press

#include <string.h>
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/spinlock.h>
#include <drivers/behavior.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/behavior.h>
#include <drivers/behavior/lvgl_key_press.h>

#if defined(CONFIG_HW75_SCREEN_CONFIG)
#include <app/screen_app.h>
#include <app/screen_config.h>
#endif

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#define LVKP_MSGQ_COUNT 10
K_MSGQ_DEFINE(lvkp_msgq, sizeof(lv_indev_data_t), LVKP_MSGQ_COUNT, 4);

static lv_indev_drv_t indev_drv;
static lv_indev_t *indev = NULL;

static void lvkp_enqueue(uint32_t key, lv_indev_state_t state)
{
	lv_indev_data_t data = {
		.key = key,
		.state = state,
	};

	int ret = k_msgq_put(&lvkp_msgq, &data, K_NO_WAIT);
	if (ret != 0) {
		LOG_ERR("Could put input data into queue: %s", strerror(ret));
	}
}

#if defined(CONFIG_HW75_SCREEN_CONFIG)
struct lvkp_slot {
	uint32_t key;
	bool pressed;
	bool long_fired;
	struct k_work_delayable long_work;
};

static struct k_spinlock slots_lock;
static struct lvkp_slot slots[2] = {
	{ .key = LV_KEY_PREV },
	{ .key = LV_KEY_NEXT },
};

static struct lvkp_slot *lvkp_slot_for_key(uint32_t key)
{
	for (size_t i = 0; i < ARRAY_SIZE(slots); i++) {
		if (slots[i].key == key) {
			return &slots[i];
		}
	}
	return NULL;
}

static void lvkp_long_press_cb(struct k_work *work)
{
	struct k_work_delayable *dwork = k_work_delayable_from_work(work);
	struct lvkp_slot *slot = CONTAINER_OF(dwork, struct lvkp_slot, long_work);
	uint32_t key = 0;
	bool fire = false;

	k_spinlock_key_t lock = k_spin_lock(&slots_lock);
	if (slot->pressed && !slot->long_fired) {
		slot->long_fired = true;
		key = slot->key;
		fire = true;
	}
	k_spin_unlock(&slots_lock, lock);

	if (fire) {
		screen_app_handle_long_press(key);
	}
}

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
				     struct zmk_behavior_binding_event event)
{
	ARG_UNUSED(event);

	if (!indev) {
		return 0;
	}

	struct lvkp_slot *slot = lvkp_slot_for_key(binding->param1);
	if (slot == NULL) {
		lvkp_enqueue(binding->param1, LV_INDEV_STATE_PRESSED);
		return 0;
	}

	k_spinlock_key_t lock = k_spin_lock(&slots_lock);
	slot->pressed = true;
	slot->long_fired = false;
	k_spin_unlock(&slots_lock, lock);

	uint16_t hold_ms = screen_config_long_press_ms();
	if (hold_ms < APP_SCREEN_LONG_PRESS_MS_MIN) {
		hold_ms = APP_SCREEN_LONG_PRESS_MS_MIN;
	}
	k_work_schedule(&slot->long_work, K_MSEC(hold_ms));
	return 0;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
				      struct zmk_behavior_binding_event event)
{
	ARG_UNUSED(event);

	if (!indev) {
		return 0;
	}

	struct lvkp_slot *slot = lvkp_slot_for_key(binding->param1);
	if (slot == NULL) {
		lvkp_enqueue(binding->param1, LV_INDEV_STATE_RELEASED);
		return 0;
	}

	bool pressed = false;
	bool long_fired = false;

	k_spinlock_key_t lock = k_spin_lock(&slots_lock);
	if (slot->pressed) {
		pressed = true;
		long_fired = slot->long_fired;
		slot->pressed = false;
		slot->long_fired = false;
	}
	k_spin_unlock(&slots_lock, lock);

	if (!pressed) {
		return 0;
	}

	k_work_cancel_delayable(&slot->long_work);

	if (!long_fired && screen_app_handle_short_press(slot->key)) {
		lvkp_enqueue(slot->key, LV_INDEV_STATE_PRESSED);
		lvkp_enqueue(slot->key, LV_INDEV_STATE_RELEASED);
	}
	return 0;
}
#else
static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
				     struct zmk_behavior_binding_event event)
{
	ARG_UNUSED(event);

	if (!indev) {
		return 0;
	}

	lvkp_enqueue(binding->param1, LV_INDEV_STATE_PRESSED);
	return 0;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
				      struct zmk_behavior_binding_event event)
{
	ARG_UNUSED(event);

	if (!indev) {
		return 0;
	}

	lvkp_enqueue(binding->param1, LV_INDEV_STATE_RELEASED);
	return 0;
}
#endif /* CONFIG_HW75_SCREEN_CONFIG */

static const struct behavior_driver_api behavior_lvgl_key_press_driver_api = {
	.binding_pressed = on_keymap_binding_pressed,
	.binding_released = on_keymap_binding_released
};

static void indev_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
	ARG_UNUSED(drv);

	if (k_msgq_get(&lvkp_msgq, data, K_NO_WAIT) == 0) {
		LOG_DBG("Got key %d: %d", data->key, data->state);
	}

	data->continue_reading = k_msgq_num_used_get(&lvkp_msgq) > 0;
}

lv_indev_t *behavior_lvgl_get_indev(void)
{
	if (!indev) {
		lv_indev_drv_init(&indev_drv);
		indev_drv.type = LV_INDEV_TYPE_KEYPAD;
		indev_drv.read_cb = indev_read_cb;
		indev = lv_indev_drv_register(&indev_drv);
	}

	return indev;
}

static int behavior_lvgl_key_press_init(const struct device *dev)
{
	ARG_UNUSED(dev);
#if defined(CONFIG_HW75_SCREEN_CONFIG)
	for (size_t i = 0; i < ARRAY_SIZE(slots); i++) {
		k_work_init_delayable(&slots[i].long_work, lvkp_long_press_cb);
	}
#endif
	return 0;
};

DEVICE_DT_INST_DEFINE(0, behavior_lvgl_key_press_init, NULL, NULL, NULL, APPLICATION,
		      CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_lvgl_key_press_driver_api);

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
