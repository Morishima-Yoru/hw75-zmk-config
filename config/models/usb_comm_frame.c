/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <string.h>

#include <app/usb_comm_frame.h>

void usb_comm_frame_init(struct usb_comm_frame *frame, uint8_t *buf, uint32_t capacity)
{
	frame->buf = buf;
	frame->capacity = capacity;
	frame->len = 0;
	frame->completed = false;
}

enum usb_comm_frame_result usb_comm_frame_push(struct usb_comm_frame *frame,
					       const uint8_t *packet, uint32_t packet_len)
{
	if (packet_len == 0) {
		return USB_COMM_FRAME_INVALID;
	}

	uint32_t accumulated = frame->completed ? 0 : frame->len;

	if (accumulated + packet_len > frame->capacity) {
		frame->len = 0;
		frame->completed = false;
		return USB_COMM_FRAME_OVERFLOW;
	}

	uint32_t payload_len = packet[0];

	if (payload_len + 1 > packet_len) {
		return USB_COMM_FRAME_INVALID;
	}

	if (frame->completed) {
		frame->len = 0;
		frame->completed = false;
	}

	if (payload_len != 0) {
		memcpy(frame->buf + frame->len, packet + 1, payload_len);
		frame->len += payload_len;
	}

	if (payload_len + 1 < packet_len) {
		frame->completed = true;
		return USB_COMM_FRAME_COMPLETE;
	}

	return USB_COMM_FRAME_MORE;
}

const uint8_t *usb_comm_frame_data(const struct usb_comm_frame *frame)
{
	return frame->buf;
}

uint32_t usb_comm_frame_len(const struct usb_comm_frame *frame)
{
	return frame->len;
}
