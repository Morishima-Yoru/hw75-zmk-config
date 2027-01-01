/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>
#include <string.h>

#include <app/qmk_keycode.h>

#include "test.h"

/* ZMK encodes HID usages as (page << 16) | usage and applies modifiers as
 * (mods << 24) | encoded. Keyboard page is 0x07, consumer page is 0x0C.
 * The expected values below are hardcoded from those encodings and the
 * HID Usage Tables (keyboard page 0x07, consumer page 0x0C) rather than
 * computed with the implementation's macros.
 */

static void check_mouse_move(uint32_t code, int8_t x, int8_t y)
{
	struct qmk_mouse_key key;

	CHECK(qmk_mouse_key_decode(code, &key));
	CHECK_EQ(key.action, QMK_MOUSE_ACTION_MOVE);
	CHECK_EQ(key.x, x);
	CHECK_EQ(key.y, y);
	CHECK_EQ(key.wheel, 0);
	CHECK_EQ(key.button, 0);
	CHECK(qmk_keycode_is_mouse(code));
}

static void check_mouse_button(uint32_t code, uint8_t button)
{
	struct qmk_mouse_key key;

	CHECK(qmk_mouse_key_decode(code, &key));
	CHECK_EQ(key.action, QMK_MOUSE_ACTION_BUTTON);
	CHECK_EQ(key.x, 0);
	CHECK_EQ(key.y, 0);
	CHECK_EQ(key.wheel, 0);
	CHECK_EQ(key.button, button);
	CHECK(qmk_keycode_is_mouse(code));
}

static void check_mouse_wheel(uint32_t code, int8_t wheel)
{
	struct qmk_mouse_key key;

	CHECK(qmk_mouse_key_decode(code, &key));
	CHECK_EQ(key.action, QMK_MOUSE_ACTION_WHEEL);
	CHECK_EQ(key.x, 0);
	CHECK_EQ(key.y, 0);
	CHECK_EQ(key.wheel, wheel);
	CHECK_EQ(key.button, 0);
	CHECK(qmk_keycode_is_mouse(code));
}

static void check_mouse_unsupported(uint32_t code)
{
	struct qmk_mouse_key key;

	CHECK(qmk_mouse_key_decode(code, &key));
	CHECK_EQ(key.action, QMK_MOUSE_ACTION_UNSUPPORTED);
	CHECK_EQ(key.x, 0);
	CHECK_EQ(key.y, 0);
	CHECK_EQ(key.wheel, 0);
	CHECK_EQ(key.button, 0);
	CHECK(!qmk_keycode_is_mouse(code));
}

static void test_mouse_decode_move(void)
{
	/* QMK_MOUSE_UP=0xCD / QMK_MOUSE_UP_ALIAS=0xF0: y = -1 */
	check_mouse_move(0xCD, 0, -1);
	check_mouse_move(0xF0, 0, -1);
	/* QMK_MOUSE_DOWN=0xCE / 0xF1: y = 1 */
	check_mouse_move(0xCE, 0, 1);
	check_mouse_move(0xF1, 0, 1);
	/* QMK_MOUSE_LEFT=0xCF / 0xF2: x = -1 */
	check_mouse_move(0xCF, -1, 0);
	check_mouse_move(0xF2, -1, 0);
	/* QMK_MOUSE_RIGHT=0xD0 / 0xF3: x = 1 */
	check_mouse_move(0xD0, 1, 0);
	check_mouse_move(0xF3, 1, 0);
}

static void test_mouse_decode_buttons(void)
{
	/* 0xD1..0xD8 map to buttons 1..8 */
	check_mouse_button(0xD1, 1);
	check_mouse_button(0xD2, 2);
	check_mouse_button(0xD3, 3);
	check_mouse_button(0xD4, 4);
	check_mouse_button(0xD5, 5);
	check_mouse_button(0xD6, 6);
	check_mouse_button(0xD7, 7);
	check_mouse_button(0xD8, 8);
	/* 0xF4..0xF8 alias buttons 1..5 only */
	check_mouse_button(0xF4, 1);
	check_mouse_button(0xF5, 2);
	check_mouse_button(0xF6, 3);
	check_mouse_button(0xF7, 4);
	check_mouse_button(0xF8, 5);
}

static void test_mouse_decode_wheel(void)
{
	/* wheel up */
	check_mouse_wheel(0xD9, 1);
	check_mouse_wheel(0xF9, 1);
	/* wheel down */
	check_mouse_wheel(0xDA, -1);
	check_mouse_wheel(0xFA, -1);
}

static void test_mouse_decode_unsupported(void)
{
	for (uint32_t code = 0xDB; code <= 0xDF; code++) {
		check_mouse_unsupported(code);
	}
	for (uint32_t code = 0xFB; code <= 0xFF; code++) {
		check_mouse_unsupported(code);
	}
}

static void test_mouse_decode_unknown(void)
{
	struct qmk_mouse_key key;

	/* Unknown codes return false and must zero a prefilled output. */
	const uint32_t unknown[] = { 0x00, 0x01, 0x04, 0xB0, 0xCC, 0xE0, 0x100, 0xCDCD, 0xFFFF };

	for (size_t i = 0; i < sizeof(unknown) / sizeof(unknown[0]); i++) {
		memset(&key, 0xA5, sizeof(key));
		CHECK(!qmk_mouse_key_decode(unknown[i], &key));
		CHECK_EQ(key.action, 0);
		CHECK_EQ(key.x, 0);
		CHECK_EQ(key.y, 0);
		CHECK_EQ(key.wheel, 0);
		CHECK_EQ(key.button, 0);
		CHECK(!qmk_keycode_is_mouse(unknown[i]));
	}
}

static void test_keycode_plain_keyboard(void)
{
	/* HID keyboard page 0x07: 0x04 = A, 0xA4 = keypad dot (not consumer) */
	CHECK_EQ(qmk_keycode_to_zmk(0x04), 0x00070004);
	CHECK_EQ(qmk_keycode_to_zmk(0x05), 0x00070005);
	CHECK_EQ(qmk_keycode_to_zmk(0xA4), 0x000700A4);
	/* Modifier keys 0xE0..0xE7 are plain keyboard usages here */
	for (uint32_t base = 0xE0; base <= 0xE7; base++) {
		CHECK_EQ(qmk_keycode_to_zmk(base), 0x00070000U | base);
	}
	/* Just outside the valid ranges */
	CHECK_EQ(qmk_keycode_to_zmk(0x00), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0x03), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xE8), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xE9), 0);
}

static void test_keycode_consumer(void)
{
	/* Consumer page 0x0C. QMK consumer aliases and their HID usages:
	 * A5 power 0x30, A6 sleep 0x32, A8 mute 0xE2, A9 vol+ 0xE9,
	 * AA vol- 0xEA, AB next 0xB5, AC prev 0xB6, AD stop 0xB7,
	 * AE play/pause 0xCD, B0 eject 0xB8, BB ff 0xB3, BC rew 0xB4,
	 * BD brightness+ 0x6F, BE brightness- 0x70.
	 */
	CHECK_EQ(qmk_keycode_to_zmk(0xA5), 0x000C0030);
	CHECK_EQ(qmk_keycode_to_zmk(0xA6), 0x000C0032);
	CHECK_EQ(qmk_keycode_to_zmk(0xA8), 0x000C00E2);
	CHECK_EQ(qmk_keycode_to_zmk(0xA9), 0x000C00E9);
	CHECK_EQ(qmk_keycode_to_zmk(0xAA), 0x000C00EA);
	CHECK_EQ(qmk_keycode_to_zmk(0xAB), 0x000C00B5);
	CHECK_EQ(qmk_keycode_to_zmk(0xAC), 0x000C00B6);
	CHECK_EQ(qmk_keycode_to_zmk(0xAD), 0x000C00B7);
	CHECK_EQ(qmk_keycode_to_zmk(0xAE), 0x000C00CD);
	CHECK_EQ(qmk_keycode_to_zmk(0xB0), 0x000C00B8);
	CHECK_EQ(qmk_keycode_to_zmk(0xBB), 0x000C00B3);
	CHECK_EQ(qmk_keycode_to_zmk(0xBC), 0x000C00B4);
	CHECK_EQ(qmk_keycode_to_zmk(0xBD), 0x000C006F);
	CHECK_EQ(qmk_keycode_to_zmk(0xBE), 0x000C0070);

	/* Neighboring unmapped bases */
	CHECK_EQ(qmk_keycode_to_zmk(0xA7), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xAF), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xB1), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xBF), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xFF), 0);
}

static void test_keycode_mods(void)
{
	/* QMK LC(A) = 0x0104: left ctrl (0x01) -> ZMK mods 0x01 */
	CHECK_EQ(qmk_keycode_to_zmk(0x0104), 0x01070004);
	/* QMK LS(A) = 0x0204: left shift (0x02) */
	CHECK_EQ(qmk_keycode_to_zmk(0x0204), 0x02070004);
	/* QMK LA(A) = 0x0404: left alt (0x04) */
	CHECK_EQ(qmk_keycode_to_zmk(0x0404), 0x04070004);
	/* QMK LG(A) = 0x0804: left gui (0x08) */
	CHECK_EQ(qmk_keycode_to_zmk(0x0804), 0x08070004);
	/* Bit 0x10 selects right-sided mods and is masked out when alone:
	 * 0x1004 -> (0x10 & 0x0F) << 4 = 0 -> plain A.
	 */
	CHECK_EQ(qmk_keycode_to_zmk(0x1004), 0x00070004);
	/* Right ctrl (0x10) + left ctrl (0x01) -> 0x01 << 4 = 0x10 */
	CHECK_EQ(qmk_keycode_to_zmk(0x1104), 0x10070004);
	/* 0x1F -> (0x1F & 0x0F) << 4 = 0xF0 */
	CHECK_EQ(qmk_keycode_to_zmk(0x1F04), 0xF0070004);
	/* Mods apply to consumer usages as well: 0x01A8 -> mute with ctrl */
	CHECK_EQ(qmk_keycode_to_zmk(0x01A8), 0x010C00E2);
	/* Mods with an invalid base still yield 0 */
	CHECK_EQ(qmk_keycode_to_zmk(0x0100), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0x0103), 0);
}

static void test_keycode_invalid_and_mouse(void)
{
	/* Out-of-range QMK codes */
	CHECK_EQ(qmk_keycode_to_zmk(0x0000), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0x2000), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0x2004), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xFFFF), 0);

	/* Supported mouse keys never translate to a keyboard/consumer code */
	CHECK_EQ(qmk_keycode_to_zmk(0xCD), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xD1), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xD8), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xD9), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xF4), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xFA), 0);

	/* Unsupported mouse keys also yield 0 */
	CHECK_EQ(qmk_keycode_to_zmk(0xDB), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xFB), 0);
	CHECK_EQ(qmk_keycode_to_zmk(0xFF), 0);
}

int main(void)
{
	test_mouse_decode_move();
	test_mouse_decode_buttons();
	test_mouse_decode_wheel();
	test_mouse_decode_unsupported();
	test_mouse_decode_unknown();
	test_keycode_plain_keyboard();
	test_keycode_consumer();
	test_keycode_mods();
	test_keycode_invalid_and_mouse();

	TEST_RETURN();
}
