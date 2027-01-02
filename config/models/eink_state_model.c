/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <string.h>

#include <app/eink_state_model.h>

#define EINK_STATE_MAGIC_0 0x45U /* 'E' */
#define EINK_STATE_MAGIC_1 0x49U /* 'I' */
#define EINK_STATE_MAGIC_2 0x4EU /* 'N' */
#define EINK_STATE_MAGIC_3 0x4BU /* 'K' */
#define EINK_STATE_CRC_OFFSET 20U

#define EINK_STATE_FLAG_INVERT 0x01U
#define EINK_STATE_FLAG_DITHER 0x02U
#define EINK_STATE_FLAG_MASK (EINK_STATE_FLAG_INVERT | EINK_STATE_FLAG_DITHER)

_Static_assert(EINK_STATE_HEADER_SIZE == EINK_STATE_CRC_OFFSET + 4U,
	       "Eink state header layout changed");

static uint16_t read_le16(const uint8_t *data)
{
	return (uint16_t)(data[0] | ((uint16_t)data[1] << 8));
}

static uint32_t read_le32(const uint8_t *data)
{
	return (uint32_t)data[0] | ((uint32_t)data[1] << 8) | ((uint32_t)data[2] << 16) |
	       ((uint32_t)data[3] << 24);
}

static void write_le16(uint8_t *data, uint16_t value)
{
	data[0] = (uint8_t)value;
	data[1] = (uint8_t)(value >> 8);
}

static void write_le32(uint8_t *data, uint32_t value)
{
	data[0] = (uint8_t)value;
	data[1] = (uint8_t)(value >> 8);
	data[2] = (uint8_t)(value >> 16);
	data[3] = (uint8_t)(value >> 24);
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t len)
{
	for (size_t i = 0; i < len; i++) {
		crc ^= data[i];
		for (uint8_t bit = 0; bit < 8; bit++) {
			crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
		}
	}
	return crc;
}

static size_t frame_bytes(const struct eink_state_model *model)
{
	return (size_t)(model->width / 8U) * model->height;
}

static bool model_valid(const struct eink_state_model *model)
{
	if (model == NULL || model->record == NULL || model->width == 0 ||
	    model->width % 8U != 0 || model->height == 0 ||
	    model->record_size < EINK_STATE_HEADER_SIZE) {
		return false;
	}

	return frame_bytes(model) <= model->record_size - EINK_STATE_HEADER_SIZE;
}

static uint32_t record_crc(const struct eink_state_model *model)
{
	uint32_t crc = crc32_update(0xFFFFFFFFU, model->record, EINK_STATE_CRC_OFFSET);

	crc = crc32_update(crc, model->record + EINK_STATE_HEADER_SIZE, frame_bytes(model));
	return crc ^ 0xFFFFFFFFU;
}

static void write_header(struct eink_state_model *model)
{
	uint8_t *record = model->record;
	uint8_t flags = 0;

	if (model->info.invert) {
		flags |= EINK_STATE_FLAG_INVERT;
	}
	if (model->info.dither) {
		flags |= EINK_STATE_FLAG_DITHER;
	}

	record[0] = EINK_STATE_MAGIC_0;
	record[1] = EINK_STATE_MAGIC_1;
	record[2] = EINK_STATE_MAGIC_2;
	record[3] = EINK_STATE_MAGIC_3;
	record[4] = EINK_STATE_VERSION;
	record[5] = flags;
	write_le16(record + 6, model->width);
	write_le16(record + 8, model->height);
	write_le16(record + 10, (uint16_t)model->info.threshold);
	write_le32(record + 12, model->info.id);
	record[16] = 0;
	record[17] = 0;
	record[18] = 0;
	record[19] = 0;
	write_le32(record + EINK_STATE_CRC_OFFSET, record_crc(model));
}

bool eink_state_model_init(struct eink_state_model *model, uint8_t *record,
			   size_t record_size, uint16_t width, uint16_t height)
{
	if (model == NULL || record == NULL || width == 0 || width % 8U != 0 || height == 0) {
		return false;
	}

	size_t required = EINK_STATE_HEADER_SIZE + (size_t)(width / 8U) * height;
	if (record_size < required) {
		return false;
	}

	model->record = record;
	model->record_size = record_size;
	model->width = width;
	model->height = height;
	model->present = false;
	model->info.id = 0;
	model->info.threshold = EINK_STATE_DEFAULT_THRESHOLD;
	model->info.invert = false;
	model->info.dither = false;

	return true;
}

bool eink_state_model_load(struct eink_state_model *model)
{
	if (!model_valid(model)) {
		return false;
	}

	const uint8_t *record = model->record;
	uint8_t flags = record[5];

	if (record[0] != EINK_STATE_MAGIC_0 || record[1] != EINK_STATE_MAGIC_1 ||
	    record[2] != EINK_STATE_MAGIC_2 || record[3] != EINK_STATE_MAGIC_3 ||
	    record[4] != EINK_STATE_VERSION || (flags & (uint8_t)~EINK_STATE_FLAG_MASK) != 0 ||
	    read_le16(record + 6) != model->width || read_le16(record + 8) != model->height ||
	    record[16] != 0 || record[17] != 0 || record[18] != 0 || record[19] != 0 ||
	    read_le32(record + EINK_STATE_CRC_OFFSET) != record_crc(model)) {
		model->present = false;
		return false;
	}

	model->info.id = read_le32(record + 12);
	model->info.threshold = read_le16(record + 10);
	model->info.invert = (flags & EINK_STATE_FLAG_INVERT) != 0;
	model->info.dither = (flags & EINK_STATE_FLAG_DITHER) != 0;
	model->present = true;
	return true;
}

bool eink_state_model_set_full(struct eink_state_model *model, const struct eink_state_info *info,
			       const uint8_t *bits, size_t bits_len)
{
	if (!model_valid(model) || info == NULL || bits == NULL || info->threshold > UINT16_MAX ||
	    bits_len != frame_bytes(model)) {
		return false;
	}

	memcpy(model->record + EINK_STATE_HEADER_SIZE, bits, bits_len);
	model->info = *info;
	model->present = true;
	write_header(model);
	return true;
}

bool eink_state_model_set_region(struct eink_state_model *model, uint16_t x, uint16_t y,
				 uint16_t width, uint16_t height, const uint8_t *bits,
				 size_t bits_len, const struct eink_state_info *info)
{
	if (!model_valid(model) || bits == NULL || width == 0 || height == 0 || x % 8U != 0 ||
	    width % 8U != 0 || x > model->width || width > model->width - x ||
	    y > model->height || height > model->height - y) {
		return false;
	}
	if (info != NULL && info->threshold > UINT16_MAX) {
		return false;
	}

	size_t row_bytes = width / 8U;
	if (bits_len != row_bytes * height) {
		return false;
	}

	size_t stride = model->width / 8U;
	uint8_t *frame = model->record + EINK_STATE_HEADER_SIZE;

	for (uint16_t row = 0; row < height; row++) {
		memcpy(frame + (size_t)(y + row) * stride + x / 8U,
		       bits + (size_t)row * row_bytes, row_bytes);
	}

	if (info != NULL) {
		model->info = *info;
	}
	model->present = true;
	write_header(model);
	return true;
}

bool eink_state_model_present(const struct eink_state_model *model)
{
	return model != NULL && model->present;
}

const struct eink_state_info *eink_state_model_info(const struct eink_state_model *model)
{
	return model != NULL && model->present ? &model->info : NULL;
}

const uint8_t *eink_state_model_bits(const struct eink_state_model *model)
{
	return model != NULL && model->present ? model->record + EINK_STATE_HEADER_SIZE : NULL;
}

const uint8_t *eink_state_model_record(const struct eink_state_model *model)
{
	return model != NULL ? model->record : NULL;
}

size_t eink_state_model_record_size(const struct eink_state_model *model)
{
	if (model == NULL || model->record == NULL || model->width == 0 ||
	    model->width % 8U != 0 || model->height == 0) {
		return 0;
	}

	return EINK_STATE_HEADER_SIZE + frame_bytes(model);
}
