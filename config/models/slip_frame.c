/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/slip_frame.h>

void slip_frame_decoder_init(struct slip_frame_decoder *decoder)
{
	decoder->state = SLIP_FRAME_STATE_SKIP;
}

uint32_t slip_frame_encode_byte(uint8_t byte, uint8_t out[2])
{
	if (byte == SLIP_FRAME_END) {
		out[0] = SLIP_FRAME_ESC;
		out[1] = SLIP_FRAME_ESC_END;
		return 2;
	}

	if (byte == SLIP_FRAME_ESC) {
		out[0] = SLIP_FRAME_ESC;
		out[1] = SLIP_FRAME_ESC_ESC;
		return 2;
	}

	out[0] = byte;
	return 1;
}

enum slip_frame_decode_result slip_frame_decode(struct slip_frame_decoder *decoder, uint8_t byte,
						uint32_t accumulated_len, uint8_t *out)
{
	switch (decoder->state) {
	case SLIP_FRAME_STATE_SKIP:
		if (byte == SLIP_FRAME_END) {
			decoder->state = SLIP_FRAME_STATE_BYTE;
		}
		return SLIP_FRAME_DECODE_NONE;
	case SLIP_FRAME_STATE_BYTE:
		if (byte == SLIP_FRAME_ESC) {
			decoder->state = SLIP_FRAME_STATE_ESC;
			return SLIP_FRAME_DECODE_NONE;
		}
		if (byte == SLIP_FRAME_END) {
			if (accumulated_len > 0) {
				return SLIP_FRAME_DECODE_COMPLETE;
			}
			return SLIP_FRAME_DECODE_IGNORED;
		}
		*out = byte;
		return SLIP_FRAME_DECODE_BYTE;
	case SLIP_FRAME_STATE_ESC:
		if (byte == SLIP_FRAME_ESC_END) {
			*out = SLIP_FRAME_END;
			decoder->state = SLIP_FRAME_STATE_BYTE;
			return SLIP_FRAME_DECODE_BYTE;
		}
		if (byte == SLIP_FRAME_ESC_ESC) {
			*out = SLIP_FRAME_ESC;
			decoder->state = SLIP_FRAME_STATE_BYTE;
			return SLIP_FRAME_DECODE_BYTE;
		}
		decoder->state = SLIP_FRAME_STATE_SKIP;
		return SLIP_FRAME_DECODE_NONE;
	}

	return SLIP_FRAME_DECODE_NONE;
}
