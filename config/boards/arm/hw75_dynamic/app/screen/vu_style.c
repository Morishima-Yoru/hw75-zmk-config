/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/vu_style.h>
#include <app/vu_style_render.h>

#include <string.h>

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/spinlock.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define VU_STYLE_SETTINGS_SUBTREE "app/vu"
#define VU_STYLE_SETTINGS_KEY "style"

struct vu_style_record {
	uint32_t id;
	uint16_t len;
	uint8_t program[APP_VU_STYLE_MAX_PROGRAM_SIZE];
};

static struct k_spinlock style_lock;
static uint32_t active_id = APP_VU_STYLE_ID_DEFAULT;
static uint16_t active_len;
static uint8_t active_program[APP_VU_STYLE_MAX_PROGRAM_SIZE];
/* Scratch buffers keep large records off the USB and display thread stacks. */
static struct vu_style_record save_record;
static uint8_t render_buf[APP_VU_STYLE_MAX_PROGRAM_SIZE];

uint32_t vu_style_id(void)
{
	k_spinlock_key_t key = k_spin_lock(&style_lock);
	uint32_t id = active_id;

	k_spin_unlock(&style_lock, key);
	return id;
}

int vu_style_set(uint32_t id, const uint8_t *program, size_t len)
{
	int ret = vu_style_program_validate(program, len);

	if (ret != 0) {
		return ret;
	}

	k_spinlock_key_t key = k_spin_lock(&style_lock);

	active_id = id;
	active_len = (uint16_t)len;
	memcpy(active_program, program, len);
	k_spin_unlock(&style_lock, key);

	memset(&save_record, 0, sizeof(save_record));
	save_record.id = id;
	save_record.len = (uint16_t)len;
	memcpy(save_record.program, program, len);

	ret = settings_save_one(VU_STYLE_SETTINGS_SUBTREE "/" VU_STYLE_SETTINGS_KEY, &save_record,
				sizeof(save_record));
	if (ret != 0) {
		LOG_ERR("Failed saving VU style: %d", ret);
	}

	return ret;
}

void vu_style_render(uint8_t *buffer, float heat, float peak)
{
	size_t len;

	k_spinlock_key_t key = k_spin_lock(&style_lock);

	len = active_len;
	if (len > 0) {
		memcpy(render_buf, active_program, len);
	}
	k_spin_unlock(&style_lock, key);

	if (len == 0) {
		const uint8_t *default_program = vu_style_render_default_program(&len);

		memcpy(render_buf, default_program, len);
	}

	vu_style_render_program(buffer, render_buf, len, heat, peak);
}

static int vu_style_settings_load_cb(const char *name, size_t len, settings_read_cb read_cb,
				     void *cb_arg, void *param)
{
	ARG_UNUSED(param);

	const char *next;

	if (!settings_name_steq(name, VU_STYLE_SETTINGS_KEY, &next) || next) {
		return 0;
	}

	if (len != sizeof(struct vu_style_record)) {
		LOG_ERR("Invalid VU style record size: %d", len);
		return 0;
	}

	struct vu_style_record record;
	int ret = read_cb(cb_arg, &record, sizeof(record));

	if (ret < 0) {
		LOG_ERR("Failed reading VU style: %d", ret);
		return 0;
	}

	if (vu_style_program_validate(record.program, record.len) != 0) {
		LOG_ERR("Invalid VU style program in settings");
		return 0;
	}

	k_spinlock_key_t key = k_spin_lock(&style_lock);

	active_id = record.id;
	active_len = record.len;
	memcpy(active_program, record.program, record.len);
	k_spin_unlock(&style_lock, key);

	return 0;
}

static int vu_style_init(const struct device *dev)
{
	ARG_UNUSED(dev);

	int ret = settings_load_subtree_direct(VU_STYLE_SETTINGS_SUBTREE,
					       vu_style_settings_load_cb, NULL);

	if (ret != 0) {
		LOG_ERR("Failed to load VU style settings: %d", ret);
	}

	return 0;
}

SYS_INIT(vu_style_init, APPLICATION, 86);
