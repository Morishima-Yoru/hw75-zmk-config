/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

struct usb_comm_tx {
	const uint8_t *data;
	uint32_t len;
	uint32_t offset;
	uint8_t report_id;
	bool done;
};

void usb_comm_tx_init(struct usb_comm_tx *tx, uint8_t report_id, const uint8_t *data,
		      uint32_t len);

/*
 * Write the next HID report into `report` (`report_size` bytes).
 *
 * Layout: report[0] = report ID, report[1] = chunk length, report[2..] =
 * payload chunk. At most `min(report_size - 2, 255)` payload bytes are copied
 * per report; bytes beyond the chunk are left untouched. A zero-length payload
 * produces a single report with length 0.
 *
 * Returns true when a report was produced, false once all payload bytes have
 * been emitted (or the report cannot hold a length byte and payload).
 */
bool usb_comm_tx_next(struct usb_comm_tx *tx, uint8_t *report, uint32_t report_size);
