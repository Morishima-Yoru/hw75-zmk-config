/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <string.h>

#include <app/usb_comm_tx.h>

void usb_comm_tx_init(struct usb_comm_tx *tx, uint8_t report_id, const uint8_t *data,
		      uint32_t len)
{
	tx->data = data;
	tx->len = len;
	tx->offset = 0;
	tx->report_id = report_id;
	tx->done = false;
}

bool usb_comm_tx_next(struct usb_comm_tx *tx, uint8_t *report, uint32_t report_size)
{
	if (tx->done || report_size < 2) {
		return false;
	}

	uint32_t remaining = tx->len - tx->offset;
	uint32_t capacity = report_size - 2;

	if (capacity > UINT8_MAX) {
		capacity = UINT8_MAX;
	}
	if (remaining > 0 && capacity == 0) {
		return false;
	}

	uint32_t chunk = (remaining < capacity) ? remaining : capacity;

	report[0] = tx->report_id;
	report[1] = (uint8_t)(chunk & 0xFF);

	if (chunk != 0) {
		memcpy(report + 2, tx->data + tx->offset, chunk);
		tx->offset += chunk;
	}

	if (tx->offset >= tx->len) {
		tx->done = true;
	}

	return true;
}
