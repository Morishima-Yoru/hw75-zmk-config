/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <app/typing_heat.h>

#define VU_METER_MODEL_BUCKET_MS 50U
#define VU_METER_MODEL_BUCKETS_PER_SEC (1000U / VU_METER_MODEL_BUCKET_MS)
#define VU_METER_MODEL_MAX_WINDOW_S 10U
#define VU_METER_MODEL_MAX_BUCKETS                                                               \
	(VU_METER_MODEL_MAX_WINDOW_S * VU_METER_MODEL_BUCKETS_PER_SEC)

struct vu_meter_model {
	struct typing_heat heat;
	float peak;
	uint16_t buckets[VU_METER_MODEL_MAX_BUCKETS];
	uint32_t last_bucket_tick;
	bool bucket_started;
};

void vu_meter_model_reset(struct vu_meter_model *m, int64_t now_ms);
void vu_meter_model_tick(struct vu_meter_model *m, int64_t now_ms, uint16_t half_life_ms,
			 uint32_t keys, bool clear_peak);
int64_t vu_meter_model_last_update_ms(const struct vu_meter_model *m);
float vu_meter_model_heat(const struct vu_meter_model *m);
float vu_meter_model_peak(const struct vu_meter_model *m);
int vu_meter_model_wpm(const struct vu_meter_model *m, uint32_t window_s);
