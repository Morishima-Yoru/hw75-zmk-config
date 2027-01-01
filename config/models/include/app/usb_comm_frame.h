/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

enum usb_comm_frame_result {
	USB_COMM_FRAME_MORE = 0,
	USB_COMM_FRAME_COMPLETE,
	USB_COMM_FRAME_INVALID,
	USB_COMM_FRAME_OVERFLOW,
};

struct usb_comm_frame {
	uint8_t *buf;
	uint32_t capacity;
	uint32_t len;
	bool completed;
};

void usb_comm_frame_init(struct usb_comm_frame *frame, uint8_t *buf, uint32_t capacity);
enum usb_comm_frame_result usb_comm_frame_push(struct usb_comm_frame *frame,
					       const uint8_t *packet, uint32_t packet_len);
const uint8_t *usb_comm_frame_data(const struct usb_comm_frame *frame);
uint32_t usb_comm_frame_len(const struct usb_comm_frame *frame);
