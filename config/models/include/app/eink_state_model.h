/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EINK_STATE_HEADER_SIZE 24U
#define EINK_STATE_VERSION 1U
#define EINK_STATE_DEFAULT_THRESHOLD 128U

struct eink_state_info {
	uint32_t id;
	uint32_t threshold;
	bool invert;
	bool dither;
};

/*
 * Shadow of the E-ink frame kept as a flash-friendly record: a 24-byte header
 * (magic "EINK", version, flags, geometry, metadata, CRC32) followed by the
 * packed frame bits (width / 8 bytes per row).
 */
struct eink_state_model {
	uint8_t *record;
	size_t record_size;
	uint16_t width;
	uint16_t height;
	bool present;
	struct eink_state_info info;
};

/*
 * Bind the model to a record buffer. width must be a non-zero multiple of 8,
 * height must be non-zero, and record_size must cover EINK_STATE_HEADER_SIZE
 * plus width / 8 * height frame bytes. Does not inspect record contents: info
 * is reset to defaults (id 0, EINK_STATE_DEFAULT_THRESHOLD, no flags) and
 * present is cleared. Invalid arguments return false and leave the model
 * untouched.
 */
bool eink_state_model_init(struct eink_state_model *model, uint8_t *record,
			   size_t record_size, uint16_t width, uint16_t height);

/*
 * Validate the bound record (magic, version, known flags only, zero reserved
 * bytes, geometry, and CRC over the first 20 header bytes plus the frame). On
 * success present is set and info is loaded from the header. On any failure
 * present is cleared, info is left unchanged, and the record bytes are not
 * modified.
 */
bool eink_state_model_load(struct eink_state_model *model);

/*
 * Replace the whole frame with bits and store info. threshold must fit in 16
 * bits and bits must hold exactly width / 8 * height bytes. Rewrites header
 * and CRC. On failure returns false and leaves the model and record untouched.
 */
bool eink_state_model_set_full(struct eink_state_model *model,
			       const struct eink_state_info *info, const uint8_t *bits,
			       size_t bits_len);

/*
 * Copy a byte-aligned rectangle into the frame and rewrite header and CRC.
 * x and width must be multiples of 8, the region must fit the frame, and bits
 * must hold width / 8 * height bytes. info replaces the stored metadata when
 * non-NULL (threshold must fit in 16 bits). Sets present on success. On failure
 * returns false and leaves the model and record untouched.
 */
bool eink_state_model_set_region(struct eink_state_model *model, uint16_t x, uint16_t y,
				 uint16_t width, uint16_t height, const uint8_t *bits,
				 size_t bits_len, const struct eink_state_info *info);

bool eink_state_model_present(const struct eink_state_model *model);
const struct eink_state_info *eink_state_model_info(const struct eink_state_model *model);
const uint8_t *eink_state_model_bits(const struct eink_state_model *model);
const uint8_t *eink_state_model_record(const struct eink_state_model *model);
size_t eink_state_model_record_size(const struct eink_state_model *model);
