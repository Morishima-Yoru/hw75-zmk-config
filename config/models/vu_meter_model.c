/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/vu_meter_model.h>

#include <limits.h>
#include <string.h>

#define VU_HEAT_SNAP 0.01f

void vu_meter_model_reset(struct vu_meter_model *m, int64_t now_ms)
{
	typing_heat_reset(&m->heat, now_ms);
	m->peak = 0.0f;
	memset(m->buckets, 0, sizeof(m->buckets));
	m->last_bucket_tick = 0;
	m->bucket_started = false;
}

static void advance_buckets(struct vu_meter_model *m, uint32_t now_ms)
{
	uint32_t tick = now_ms / VU_METER_MODEL_BUCKET_MS;

	if (!m->bucket_started) {
		memset(m->buckets, 0, sizeof(m->buckets));
		m->last_bucket_tick = tick;
		m->bucket_started = true;
		return;
	}

	uint32_t delta = tick - m->last_bucket_tick;

	if (delta > VU_METER_MODEL_MAX_BUCKETS) {
		delta = VU_METER_MODEL_MAX_BUCKETS;
	}

	for (uint32_t i = 0; i < delta; i++) {
		m->last_bucket_tick++;
		m->buckets[m->last_bucket_tick % VU_METER_MODEL_MAX_BUCKETS] = 0;
	}
}

void vu_meter_model_tick(struct vu_meter_model *m, int64_t now_ms, uint16_t half_life_ms,
			 uint32_t keys, bool clear_peak)
{
	int64_t dt = now_ms - typing_heat_last_update_ms(&m->heat);
	enum typing_heat_result result = typing_heat_update(&m->heat, now_ms, half_life_ms, keys);

	if (result == TYPING_HEAT_NO_CHANGE) {
		return;
	}

	if (result == TYPING_HEAT_RESET) {
		m->peak = 0.0f;
		memset(m->buckets, 0, sizeof(m->buckets));
		m->last_bucket_tick = 0;
		m->bucket_started = false;
	} else {
		uint32_t half_life = typing_heat_effective_half_life(half_life_ms);

		m->peak *= typing_heat_decay_factor(dt, half_life * 2U);
	}

	advance_buckets(m, (uint32_t)now_ms);

	float heat = typing_heat_value(&m->heat);

	if (keys > 0) {
		if (heat > m->peak) {
			m->peak = heat;
		}

		uint32_t slot = m->last_bucket_tick % VU_METER_MODEL_MAX_BUCKETS;
		uint32_t next = m->buckets[slot] + keys;

		m->buckets[slot] = (uint16_t)(next > UINT16_MAX ? UINT16_MAX : next);
	}

	typing_heat_snap_below(&m->heat, VU_HEAT_SNAP);
	heat = typing_heat_value(&m->heat);
	if (m->peak > TYPING_HEAT_MAX) {
		m->peak = TYPING_HEAT_MAX;
	}

	if (clear_peak) {
		m->peak = heat;
	}

	if (m->peak < heat) {
		m->peak = heat;
	}
}

int64_t vu_meter_model_last_update_ms(const struct vu_meter_model *m)
{
	return typing_heat_last_update_ms(&m->heat);
}

float vu_meter_model_heat(const struct vu_meter_model *m)
{
	return typing_heat_value(&m->heat);
}

float vu_meter_model_peak(const struct vu_meter_model *m)
{
	return m->peak;
}

int vu_meter_model_wpm(const struct vu_meter_model *m, uint32_t window_s)
{
	if (window_s == 0) {
		return 0;
	}

	uint32_t slots = window_s * VU_METER_MODEL_BUCKETS_PER_SEC;
	uint32_t sum = 0;

	if (slots > VU_METER_MODEL_MAX_BUCKETS) {
		slots = VU_METER_MODEL_MAX_BUCKETS;
	}

	for (uint32_t i = 0; i < slots; i++) {
		sum += m->buckets[(m->last_bucket_tick + VU_METER_MODEL_MAX_BUCKETS - i) %
				  VU_METER_MODEL_MAX_BUCKETS];
	}

	return (int)((sum * 12U + window_s / 2U) / window_s);
}
