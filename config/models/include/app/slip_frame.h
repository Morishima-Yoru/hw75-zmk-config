/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>

#define SLIP_FRAME_END 0xC0
#define SLIP_FRAME_ESC 0xDB
#define SLIP_FRAME_ESC_END 0xDC
#define SLIP_FRAME_ESC_ESC 0xDD

enum slip_frame_state {
	SLIP_FRAME_STATE_SKIP,
	SLIP_FRAME_STATE_BYTE,
	SLIP_FRAME_STATE_ESC,
};

struct slip_frame_decoder {
	enum slip_frame_state state;
};

#define SLIP_FRAME_DECODER_INIT                                                                    \
	{                                                                                          \
		.state = SLIP_FRAME_STATE_SKIP,                                                    \
	}

enum slip_frame_decode_result {
	SLIP_FRAME_DECODE_NONE = 0,
	SLIP_FRAME_DECODE_BYTE,
	SLIP_FRAME_DECODE_COMPLETE,
	SLIP_FRAME_DECODE_IGNORED,
};

void slip_frame_decoder_init(struct slip_frame_decoder *decoder);
uint32_t slip_frame_encode_byte(uint8_t byte, uint8_t out[2]);
enum slip_frame_decode_result slip_frame_decode(struct slip_frame_decoder *decoder, uint8_t byte,
						uint32_t accumulated_len, uint8_t *out);
