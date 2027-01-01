/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <errno.h>
#include <stdbool.h>
#include <string.h>

#include <app/slip_frame.h>

#include "test.h"

static uint32_t encode_frame(const uint8_t *payload, uint32_t len, uint8_t *out)
{
	uint8_t tmp[2];
	uint32_t out_len = 0;

	out[out_len++] = SLIP_FRAME_END;
	for (uint32_t i = 0; i < len; i++) {
		uint32_t count = slip_frame_encode_byte(payload[i], tmp);

		for (uint32_t j = 0; j < count; j++) {
			out[out_len++] = tmp[j];
		}
	}
	out[out_len++] = SLIP_FRAME_END;

	return out_len;
}

static enum slip_frame_decode_result decode_byte(struct slip_frame_decoder *decoder,
						 uint8_t *buf, uint32_t *len, uint8_t byte)
{
	uint8_t out = 0;
	enum slip_frame_decode_result result =
		slip_frame_decode(decoder, byte, *len, &out);

	if (result == SLIP_FRAME_DECODE_BYTE) {
		buf[*len] = out;
		*len += 1;
	}

	return result;
}

static void test_encode_constants(void)
{
	CHECK_EQ(SLIP_FRAME_END, 0xC0);
	CHECK_EQ(SLIP_FRAME_ESC, 0xDB);
	CHECK_EQ(SLIP_FRAME_ESC_END, 0xDC);
	CHECK_EQ(SLIP_FRAME_ESC_ESC, 0xDD);
}

static void test_encode_empty_and_plain_payloads(void)
{
	uint8_t out[64];
	uint32_t len;
	const uint8_t plain[] = { 'a', 'b', 'c' };
	const uint8_t expected_plain[] = { SLIP_FRAME_END, 'a', 'b', 'c', SLIP_FRAME_END };

	len = encode_frame(NULL, 0, out);
	CHECK_EQ(len, 2);
	CHECK_EQ(out[0], SLIP_FRAME_END);
	CHECK_EQ(out[1], SLIP_FRAME_END);

	len = encode_frame(plain, sizeof(plain), out);
	CHECK_EQ(len, sizeof(expected_plain));
	CHECK_EQ(memcmp(out, expected_plain, sizeof(expected_plain)), 0);
}

static void test_encode_end_and_escape_bytes(void)
{
	uint8_t out[64];
	uint32_t len;
	const uint8_t end_payload[] = { SLIP_FRAME_END };
	const uint8_t expected_end[] = { SLIP_FRAME_END, SLIP_FRAME_ESC, SLIP_FRAME_ESC_END,
					 SLIP_FRAME_END };
	const uint8_t esc_payload[] = { SLIP_FRAME_ESC };
	const uint8_t expected_esc[] = { SLIP_FRAME_END, SLIP_FRAME_ESC, SLIP_FRAME_ESC_ESC,
					 SLIP_FRAME_END };
	const uint8_t mixed_payload[] = { 0x01, SLIP_FRAME_END, SLIP_FRAME_ESC, 0x02 };
	const uint8_t expected_mixed[] = { SLIP_FRAME_END, 0x01, SLIP_FRAME_ESC,
					   SLIP_FRAME_ESC_END, SLIP_FRAME_ESC, SLIP_FRAME_ESC_ESC,
					   0x02, SLIP_FRAME_END };

	len = encode_frame(end_payload, sizeof(end_payload), out);
	CHECK_EQ(len, sizeof(expected_end));
	CHECK_EQ(memcmp(out, expected_end, sizeof(expected_end)), 0);

	len = encode_frame(esc_payload, sizeof(esc_payload), out);
	CHECK_EQ(len, sizeof(expected_esc));
	CHECK_EQ(memcmp(out, expected_esc, sizeof(expected_esc)), 0);

	len = encode_frame(mixed_payload, sizeof(mixed_payload), out);
	CHECK_EQ(len, sizeof(expected_mixed));
	CHECK_EQ(memcmp(out, expected_mixed, sizeof(expected_mixed)), 0);
}

static void test_encode_byte_boundaries(void)
{
	for (uint32_t b = 0; b < 256; b++) {
		uint8_t out[2] = { 0xAA, 0xAA };
		uint32_t count = slip_frame_encode_byte((uint8_t)b, out);

		if (b == SLIP_FRAME_END) {
			CHECK_EQ(count, 2);
			CHECK_EQ(out[0], SLIP_FRAME_ESC);
			CHECK_EQ(out[1], SLIP_FRAME_ESC_END);
		} else if (b == SLIP_FRAME_ESC) {
			CHECK_EQ(count, 2);
			CHECK_EQ(out[0], SLIP_FRAME_ESC);
			CHECK_EQ(out[1], SLIP_FRAME_ESC_ESC);
		} else {
			CHECK_EQ(count, 1);
			CHECK_EQ(out[0], b);
		}
	}
}

static void test_decoder_initial_skip(void)
{
	struct slip_frame_decoder decoder;
	uint8_t buf[16];
	uint32_t len = 0;

	slip_frame_decoder_init(&decoder);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_SKIP);

	CHECK_EQ(decode_byte(&decoder, buf, &len, 'a'), SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_SKIP);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_ESC),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_SKIP);
	CHECK_EQ(len, 0);

	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_BYTE);

	CHECK_EQ(decode_byte(&decoder, buf, &len, 'x'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(len, 1);
	CHECK_EQ(buf[0], 'x');
}

static void test_decoder_normal_frame_and_empty_frame_ignored(void)
{
	struct slip_frame_decoder decoder;
	uint8_t buf[16];
	uint32_t len = 0;

	slip_frame_decoder_init(&decoder);

	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_NONE);

	/* Empty frame is ignored and the decoder stays ready for payload. */
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_IGNORED);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_BYTE);
	CHECK_EQ(len, 0);

	CHECK_EQ(decode_byte(&decoder, buf, &len, 'a'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'b'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_COMPLETE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_BYTE);
	CHECK_EQ(len, 2);
	CHECK_EQ(memcmp(buf, "ab", 2), 0);

	/* Back-to-back frame: the next opening END is another empty frame. */
	len = 0;
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_IGNORED);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'c'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'd'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_COMPLETE);
	CHECK_EQ(len, 2);
	CHECK_EQ(memcmp(buf, "cd", 2), 0);
}

static void test_decoder_escaped_end_and_esc(void)
{
	struct slip_frame_decoder decoder;
	uint8_t buf[16];
	uint32_t len = 0;
	const uint8_t expected[] = { SLIP_FRAME_END, SLIP_FRAME_ESC, 'z' };

	slip_frame_decoder_init(&decoder);

	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_ESC),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_ESC);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_ESC_END),
		 SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_BYTE);
	CHECK_EQ(buf[0], SLIP_FRAME_END);

	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_ESC),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_ESC);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_ESC_ESC),
		 SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_BYTE);
	CHECK_EQ(buf[1], SLIP_FRAME_ESC);

	CHECK_EQ(decode_byte(&decoder, buf, &len, 'z'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_COMPLETE);
	CHECK_EQ(len, sizeof(expected));
	CHECK_EQ(memcmp(buf, expected, sizeof(expected)), 0);
}

static void test_decoder_invalid_escape_retains_accumulated(void)
{
	struct slip_frame_decoder decoder;
	uint8_t buf[16];
	uint32_t len = 0;

	slip_frame_decoder_init(&decoder);

	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'a'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'b'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_ESC),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_ESC);

	/* Invalid escape follower drops to SKIP, keeping "ab". */
	CHECK_EQ(decode_byte(&decoder, buf, &len, 0x00), SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_SKIP);
	CHECK_EQ(len, 2);
	CHECK_EQ(memcmp(buf, "ab", 2), 0);

	/* Bytes until the next END are skipped, but not the accumulated frame. */
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'x'), SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'y'), SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(len, 2);

	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'c'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_COMPLETE);
	CHECK_EQ(len, 3);
	CHECK_EQ(memcmp(buf, "abc", 3), 0);

	/* An END directly after an invalid escape is consumed by recovery. */
	slip_frame_decoder_init(&decoder);
	len = 0;
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'a'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_ESC),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_SKIP);
	CHECK_EQ(len, 1);
	CHECK_EQ(buf[0], 'a');

	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'b'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_COMPLETE);
	CHECK_EQ(len, 2);
	CHECK_EQ(memcmp(buf, "ab", 2), 0);
}

static void test_decoder_state_reset(void)
{
	struct slip_frame_decoder decoder;
	uint8_t buf[16];
	uint32_t len = 0;

	slip_frame_decoder_init(&decoder);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'a'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_ESC),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_ESC);

	slip_frame_decoder_init(&decoder);
	CHECK_EQ(decoder.state, SLIP_FRAME_STATE_SKIP);
	len = 0;

	/* Reset decoder skips bytes until a fresh opening END. */
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'b'), SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_NONE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, 'c'), SLIP_FRAME_DECODE_BYTE);
	CHECK_EQ(decode_byte(&decoder, buf, &len, SLIP_FRAME_END),
		 SLIP_FRAME_DECODE_COMPLETE);
	CHECK_EQ(len, 1);
	CHECK_EQ(buf[0], 'c');
}

static void test_multi_byte_frame_assembly(void)
{
	struct slip_frame_decoder decoder;
	uint8_t payload[256];
	uint8_t encoded[512];
	uint8_t decoded[256];
	uint32_t encoded_len;
	uint32_t out_len = 0;

	for (uint32_t i = 0; i < sizeof(payload); i++) {
		payload[i] = (uint8_t)i;
	}

	encoded_len = encode_frame(payload, sizeof(payload), encoded);
	CHECK_EQ(encoded_len, 260);

	slip_frame_decoder_init(&decoder);
	for (uint32_t i = 0; i < encoded_len; i++) {
		enum slip_frame_decode_result result =
			decode_byte(&decoder, decoded, &out_len, encoded[i]);

		if (i + 1 == encoded_len) {
			CHECK_EQ(result, SLIP_FRAME_DECODE_COMPLETE);
		} else {
			CHECK(result == SLIP_FRAME_DECODE_NONE ||
			      result == SLIP_FRAME_DECODE_BYTE ||
			      result == SLIP_FRAME_DECODE_IGNORED);
		}
	}

	CHECK_EQ(out_len, sizeof(payload));
	CHECK_EQ(memcmp(decoded, payload, sizeof(payload)), 0);
}

struct sim_input {
	const uint8_t *data;
	uint32_t len;
	uint32_t pos;
};

static bool sim_read(struct sim_input *in, uint8_t *byte)
{
	if (in->pos >= in->len) {
		return false;
	}
	*byte = in->data[in->pos++];
	return true;
}

enum old_state {
	OLD_STATE_SKIP,
	OLD_STATE_BYTE,
	OLD_STATE_ESC,
};

struct old_driver {
	enum old_state state;
	struct sim_input in;
};

struct new_driver {
	struct slip_frame_decoder decoder;
	struct sim_input in;
};

static int old_receive(struct old_driver *driver, uint8_t *buf, uint32_t limit, uint32_t *len)
{
	uint8_t b;

	*len = 0;
	while (*len <= limit) {
		if (!sim_read(&driver->in, &b)) {
			return -EAGAIN;
		}

		switch (driver->state) {
		case OLD_STATE_SKIP:
			if (b == 0xC0) {
				driver->state = OLD_STATE_BYTE;
			}
			break;
		case OLD_STATE_BYTE:
			if (b == 0xDB) {
				driver->state = OLD_STATE_ESC;
			} else if (b == 0xC0) {
				if (*len > 0) {
					return 0;
				}
			} else {
				*(buf + *len) = b;
				*len += 1;
			}
			break;
		case OLD_STATE_ESC:
			if (b == 0xDC) {
				*(buf + *len) = 0xC0;
				*len += 1;
				driver->state = OLD_STATE_BYTE;
			} else if (b == 0xDD) {
				*(buf + *len) = 0xDB;
				*len += 1;
				driver->state = OLD_STATE_BYTE;
			} else {
				driver->state = OLD_STATE_SKIP;
			}
			break;
		}
	}

	return -ENOMEM;
}

static int new_receive(struct new_driver *driver, uint8_t *buf, uint32_t limit, uint32_t *len)
{
	uint8_t b;

	*len = 0;
	while (*len <= limit) {
		uint8_t out = 0;

		if (!sim_read(&driver->in, &b)) {
			return -EAGAIN;
		}

		switch (slip_frame_decode(&driver->decoder, b, *len, &out)) {
		case SLIP_FRAME_DECODE_BYTE:
			*(buf + *len) = out;
			*len += 1;
			break;
		case SLIP_FRAME_DECODE_COMPLETE:
			return 0;
		default:
			break;
		}
	}

	return -ENOMEM;
}

static void test_simulated_driver_loop_matches_old(void)
{
	static const uint8_t wire[] = {
		0x11, 0x22, SLIP_FRAME_END,
		'a', 'b', SLIP_FRAME_END,
		SLIP_FRAME_END,
		'x', SLIP_FRAME_ESC, SLIP_FRAME_ESC_END, 'y',
		SLIP_FRAME_ESC, SLIP_FRAME_ESC_ESC, SLIP_FRAME_END,
		SLIP_FRAME_END,
		'a', SLIP_FRAME_ESC, 0x00, 's', 'k', SLIP_FRAME_END, 'b', SLIP_FRAME_END,
		SLIP_FRAME_END, 'z', SLIP_FRAME_END,
	};
	static const uint8_t expected_frames[][4] = {
		{ 'a', 'b', 0, 0 },
		{ 'x', SLIP_FRAME_END, 'y', SLIP_FRAME_ESC },
		{ 'a', 'b', 0, 0 },
		{ 'z', 0, 0, 0 },
	};
	static const uint32_t expected_lens[] = { 2, 4, 2, 1 };
	struct old_driver old_driver = {
		.state = OLD_STATE_SKIP,
		.in = { .data = wire, .len = sizeof(wire), .pos = 0 },
	};
	struct new_driver new_driver;
	uint8_t old_buf[16];
	uint8_t new_buf[16];
	uint32_t old_len;
	uint32_t new_len;

	slip_frame_decoder_init(&new_driver.decoder);
	new_driver.in.data = wire;
	new_driver.in.len = sizeof(wire);
	new_driver.in.pos = 0;

	for (uint32_t frame = 0; frame < sizeof(expected_lens) / sizeof(expected_lens[0]);
	     frame++) {
		int old_ret = old_receive(&old_driver, old_buf, sizeof(old_buf) - 1, &old_len);
		int new_ret = new_receive(&new_driver, new_buf, sizeof(new_buf) - 1, &new_len);

		CHECK_EQ(old_ret, 0);
		CHECK_EQ(new_ret, old_ret);
		CHECK_EQ(new_len, old_len);
		CHECK_EQ(new_len, expected_lens[frame]);
		CHECK_EQ(memcmp(new_buf, old_buf, new_len), 0);
		CHECK_EQ(memcmp(new_buf, expected_frames[frame], expected_lens[frame]), 0);
	}

	CHECK_EQ(new_driver.decoder.state, SLIP_FRAME_STATE_BYTE);
}

static void test_simulated_driver_loop_limit_behavior_matches_old(void)
{
	static const uint8_t wire[] = {
		SLIP_FRAME_END, 1, 2, 3, 4, 5, SLIP_FRAME_END,
	};
	struct old_driver old_driver = {
		.state = OLD_STATE_SKIP,
		.in = { .data = wire, .len = sizeof(wire), .pos = 0 },
	};
	struct new_driver new_driver;
	uint8_t old_buf[16];
	uint8_t new_buf[16];
	uint32_t old_len;
	uint32_t new_len;
	int old_ret;
	int new_ret;

	slip_frame_decoder_init(&new_driver.decoder);
	new_driver.in.data = wire;
	new_driver.in.len = sizeof(wire);
	new_driver.in.pos = 0;

	/* Both loops allow writing at index `limit` before returning -ENOMEM. */
	old_ret = old_receive(&old_driver, old_buf, 2, &old_len);
	new_ret = new_receive(&new_driver, new_buf, 2, &new_len);
	CHECK_EQ(old_ret, -ENOMEM);
	CHECK_EQ(new_ret, old_ret);
	CHECK_EQ(new_len, old_len);
	CHECK_EQ(new_len, 3);
	CHECK_EQ(memcmp(new_buf, old_buf, new_len), 0);
	CHECK_EQ(new_buf[0], 1);
	CHECK_EQ(new_buf[1], 2);
	CHECK_EQ(new_buf[2], 3);

	/* The next receive call resets the output length but keeps state. */
	old_ret = old_receive(&old_driver, old_buf, sizeof(old_buf) - 1, &old_len);
	new_ret = new_receive(&new_driver, new_buf, sizeof(new_buf) - 1, &new_len);
	CHECK_EQ(old_ret, 0);
	CHECK_EQ(new_ret, old_ret);
	CHECK_EQ(new_len, old_len);
	CHECK_EQ(new_len, 2);
	CHECK_EQ(memcmp(new_buf, old_buf, new_len), 0);
	CHECK_EQ(new_buf[0], 4);
	CHECK_EQ(new_buf[1], 5);
}

int main(void)
{
	test_encode_constants();
	test_encode_empty_and_plain_payloads();
	test_encode_end_and_escape_bytes();
	test_encode_byte_boundaries();
	test_decoder_initial_skip();
	test_decoder_normal_frame_and_empty_frame_ignored();
	test_decoder_escaped_end_and_esc();
	test_decoder_invalid_escape_retains_accumulated();
	test_decoder_state_reset();
	test_multi_byte_frame_assembly();
	test_simulated_driver_loop_matches_old();
	test_simulated_driver_loop_limit_behavior_matches_old();

	TEST_RETURN();
}
