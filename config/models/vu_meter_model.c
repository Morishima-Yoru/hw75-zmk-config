/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/vu_meter_model.h>

#include <limits.h>
#include <math.h>
#include <string.h>

#define VU_BUCKET_MS 50U
#define VU_BUCKETS_PER_SEC VU_METER_MODEL_BUCKETS_PER_SEC
#define VU_MAX_BUCKETS VU_METER_MODEL_MAX_BUCKETS
#define VU_HEAT_PER_KEY 12.0f
#define VU_HEAT_MAX 100.0f
#define VU_HEAT_SNAP 0.01f
#define VU_RESET_GAP_MS 500

void vu_meter_model_reset(struct vu_meter_model *m, int64_t now_ms)
{
	m->heat = 0.0f;
	m->peak = 0.0f;
	memset(m->buckets, 0, sizeof(m->buckets));
	m->last_bucket_tick = 0;
	m->bucket_started = false;
	m->last_update_ms = now_ms;
}

static void advance_buckets(struct vu_meter_model *m, uint32_t now_ms)
{
	uint32_t tick = now_ms / VU_BUCKET_MS;

	if (!m->bucket_started) {
		memset(m->buckets, 0, sizeof(m->buckets));
		m->last_bucket_tick = tick;
		m->bucket_started = true;
		return;
	}

	uint32_t delta = tick - m->last_bucket_tick;

	if (delta > VU_MAX_BUCKETS) {
		delta = VU_MAX_BUCKETS;
	}

	for (uint32_t i = 0; i < delta; i++) {
		m->last_bucket_tick++;
		m->buckets[m->last_bucket_tick % VU_MAX_BUCKETS] = 0;
	}
}

void vu_meter_model_tick(struct vu_meter_model *m, int64_t now_ms, uint16_t half_life_ms,
			 uint32_t keys, bool clear_peak)
{
	int64_t dt = now_ms - m->last_update_ms;

	if (dt <= 0) {
		return;
	}

	if (dt > VU_RESET_GAP_MS) {
		m->heat = 0.0f;
		m->peak = 0.0f;
		memset(m->buckets, 0, sizeof(m->buckets));
		m->last_bucket_tick = 0;
		m->bucket_started = false;
	} else {
		uint32_t half_life = half_life_ms;

		if (half_life < 1) {
			half_life = 1;
		}

		m->heat *= exp2f(-(float)dt / (float)half_life);
		m->peak *= exp2f(-(float)dt / (float)(half_life * 2U));
	}

	m->last_update_ms = now_ms;
	advance_buckets(m, (uint32_t)now_ms);

	if (keys > 0) {
		m->heat += VU_HEAT_PER_KEY * (float)keys;
		if (m->heat > VU_HEAT_MAX) {
			m->heat = VU_HEAT_MAX;
		}
		if (m->heat > m->peak) {
			m->peak = m->heat;
		}

		uint32_t slot = m->last_bucket_tick % VU_MAX_BUCKETS;
		uint32_t next = m->buckets[slot] + keys;

		m->buckets[slot] = (uint16_t)(next > UINT16_MAX ? UINT16_MAX : next);
	}

	if (m->heat < VU_HEAT_SNAP) {
		m->heat = 0.0f;
	}
	if (m->peak > VU_HEAT_MAX) {
		m->peak = VU_HEAT_MAX;
	}

	if (clear_peak) {
		m->peak = m->heat;
	}

	if (m->peak < m->heat) {
		m->peak = m->heat;
	}
}

int64_t vu_meter_model_last_update_ms(const struct vu_meter_model *m)
{
	return m->last_update_ms;
}

float vu_meter_model_heat(const struct vu_meter_model *m)
{
	return m->heat;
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

	uint32_t slots = window_s * VU_BUCKETS_PER_SEC;
	uint32_t sum = 0;

	if (slots > VU_MAX_BUCKETS) {
		slots = VU_MAX_BUCKETS;
	}

	for (uint32_t i = 0; i < slots; i++) {
		sum += m->buckets[(m->last_bucket_tick + VU_MAX_BUCKETS - i) %
				  VU_MAX_BUCKETS];
	}

	return (int)((sum * 12U + window_s / 2U) / window_s);
}
