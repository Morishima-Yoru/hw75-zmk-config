/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>
#include <string.h>

#include <app/knob_text.h>

#include "test.h"

static bool bytes_eq(const char *actual, const char *expected, size_t count)
{
	return memcmp(actual, expected, count) == 0;
}

static void test_utf8_valid_ascii(void)
{
	const char ascii[] = "Hello, knob!";

	CHECK(knob_text_utf8_valid(ascii, sizeof(ascii) - 1));
	CHECK(knob_text_utf8_valid("", 0));
	CHECK(knob_text_utf8_valid("a", 1));
}

static void test_utf8_valid_two_byte(void)
{
	/* U+00A2: C2 A2 */
	const char valid[] = { (char)0xC2, (char)0xA2 };
	/* overlong C0 AF and C1 BF */
	const char overlong_c0[] = { (char)0xC0, (char)0xAF };
	const char overlong_c1[] = { (char)0xC1, (char)0xBF };

	CHECK(knob_text_utf8_valid(valid, sizeof(valid)));
	CHECK(!knob_text_utf8_valid(overlong_c0, sizeof(overlong_c0)));
	CHECK(!knob_text_utf8_valid(overlong_c1, sizeof(overlong_c1)));
}

static void test_utf8_valid_three_byte(void)
{
	/* U+20AC: E2 82 AC */
	const char valid[] = { (char)0xE2, (char)0x82, (char)0xAC };
	/* U+0800 lower bound: E0 A0 80 */
	const char min_valid[] = { (char)0xE0, (char)0xA0, (char)0x80 };
	/* overlong U+07FF: E0 9F BF */
	const char overlong[] = { (char)0xE0, (char)0x9F, (char)0xBF };
	/* surrogate U+D800: ED A0 80 */
	const char surrogate_low[] = { (char)0xED, (char)0xA0, (char)0x80 };
	/* surrogate U+DFFF: ED BF BF */
	const char surrogate_high[] = { (char)0xED, (char)0xBF, (char)0xBF };
	/* U+D7FF max before surrogates: ED 9F BF */
	const char before_surrogate[] = { (char)0xED, (char)0x9F, (char)0xBF };

	CHECK(knob_text_utf8_valid(valid, sizeof(valid)));
	CHECK(knob_text_utf8_valid(min_valid, sizeof(min_valid)));
	CHECK(!knob_text_utf8_valid(overlong, sizeof(overlong)));
	CHECK(!knob_text_utf8_valid(surrogate_low, sizeof(surrogate_low)));
	CHECK(!knob_text_utf8_valid(surrogate_high, sizeof(surrogate_high)));
	CHECK(knob_text_utf8_valid(before_surrogate, sizeof(before_surrogate)));
}

static void test_utf8_valid_four_byte(void)
{
	/* U+1F600: F0 9F 98 80 */
	const char valid[] = { (char)0xF0, (char)0x9F, (char)0x98, (char)0x80 };
	/* U+10000 lower bound: F0 90 80 80 */
	const char min_valid[] = { (char)0xF0, (char)0x90, (char)0x80, (char)0x80 };
	/* overlong U+FFFF: F0 8F BF BF */
	const char overlong[] = { (char)0xF0, (char)0x8F, (char)0xBF, (char)0xBF };
	/* U+10FFFF max: F4 8F BF BF */
	const char max_valid[] = { (char)0xF4, (char)0x8F, (char)0xBF, (char)0xBF };
	/* U+110000 out of range: F4 90 80 80 */
	const char above_max[] = { (char)0xF4, (char)0x90, (char)0x80, (char)0x80 };
	/* F5..F7 rejected */
	const char f5[] = { (char)0xF5, (char)0x80, (char)0x80, (char)0x80 };
	const char f7[] = { (char)0xF7, (char)0xBF, (char)0xBF, (char)0xBF };

	CHECK(knob_text_utf8_valid(valid, sizeof(valid)));
	CHECK(knob_text_utf8_valid(min_valid, sizeof(min_valid)));
	CHECK(!knob_text_utf8_valid(overlong, sizeof(overlong)));
	CHECK(knob_text_utf8_valid(max_valid, sizeof(max_valid)));
	CHECK(!knob_text_utf8_valid(above_max, sizeof(above_max)));
	CHECK(!knob_text_utf8_valid(f5, sizeof(f5)));
	CHECK(!knob_text_utf8_valid(f7, sizeof(f7)));
}

static void test_utf8_valid_rejects_truncated(void)
{
	const char two_trunc[] = { (char)0xC2 };
	const char three_trunc1[] = { (char)0xE2 };
	const char three_trunc2[] = { (char)0xE2, (char)0x82 };
	const char four_trunc1[] = { (char)0xF0 };
	const char four_trunc2[] = { (char)0xF0, (char)0x9F };
	const char four_trunc3[] = { (char)0xF0, (char)0x9F, (char)0x98 };

	CHECK(!knob_text_utf8_valid(two_trunc, sizeof(two_trunc)));
	CHECK(!knob_text_utf8_valid(three_trunc1, sizeof(three_trunc1)));
	CHECK(!knob_text_utf8_valid(three_trunc2, sizeof(three_trunc2)));
	CHECK(!knob_text_utf8_valid(four_trunc1, sizeof(four_trunc1)));
	CHECK(!knob_text_utf8_valid(four_trunc2, sizeof(four_trunc2)));
	CHECK(!knob_text_utf8_valid(four_trunc3, sizeof(four_trunc3)));
}

static void test_utf8_valid_rejects_bad_continuation(void)
{
	const char two_bad[] = { (char)0xC2, 0x41 };
	const char three_bad_mid[] = { (char)0xE2, 0x41, (char)0xAC };
	const char three_bad_last[] = { (char)0xE2, (char)0x82, 0x41 };
	const char four_bad_last[] = { (char)0xF0, (char)0x9F, (char)0x98, 0x41 };
	const char stray[] = { 0x80 };
	const char stray_low[] = { (char)0xBF };

	CHECK(!knob_text_utf8_valid(two_bad, sizeof(two_bad)));
	CHECK(!knob_text_utf8_valid(three_bad_mid, sizeof(three_bad_mid)));
	CHECK(!knob_text_utf8_valid(three_bad_last, sizeof(three_bad_last)));
	CHECK(!knob_text_utf8_valid(four_bad_last, sizeof(four_bad_last)));
	CHECK(!knob_text_utf8_valid(stray, sizeof(stray)));
	CHECK(!knob_text_utf8_valid(stray_low, sizeof(stray_low)));
}

static void test_utf8_valid_rejects_invalid_lead_bytes(void)
{
	const char f8[] = { (char)0xF8 };
	const char ff[] = { (char)0xFF };

	CHECK(!knob_text_utf8_valid(f8, sizeof(f8)));
	CHECK(!knob_text_utf8_valid(ff, sizeof(ff)));
}

static void test_utf8_valid_mixed_sequence(void)
{
	const char mixed[] = "A\xC2\xA2\xE2\x82\xAC\xF0\x9F\x98\x80Z";

	CHECK(knob_text_utf8_valid(mixed, sizeof(mixed) - 1));
}

static void test_label_valid_basic(void)
{
	CHECK(!knob_text_label_valid(NULL));
	CHECK(!knob_text_label_valid(""));
	CHECK(knob_text_label_valid("a"));
	CHECK(knob_text_label_valid("Keybind"));
}

static void test_label_valid_length_boundaries(void)
{
	char len31[32];
	char len32[33];

	memset(len31, 'a', 31);
	len31[31] = '\0';
	memset(len32, 'a', 32);
	len32[32] = '\0';

	CHECK_EQ(KNOB_TEXT_LABEL_LEN, 32);
	CHECK(knob_text_label_valid(len31));
	CHECK(!knob_text_label_valid(len32));
}

static void test_label_valid_embedded_nul(void)
{
	/* Embedded NUL ends the label at 1 byte; bytes after are ignored. */
	const char embedded[] = { 'a', '\0', 'b', '\0' };
	/* 31 'a' followed by NUL is valid. */
	char with_nul[32];

	memset(with_nul, 'a', 31);
	with_nul[31] = '\0';

	CHECK(knob_text_label_valid(embedded));
	CHECK(knob_text_label_valid(with_nul));
}

static void test_label_valid_rejects_bad_utf8(void)
{
	const char overlong[] = { (char)0xC0, (char)0xAF, '\0' };
	const char surrogate[] = { (char)0xED, (char)0xA0, (char)0x80, '\0' };
	const char truncated[] = { 'a', (char)0xC2, '\0' };

	CHECK(!knob_text_label_valid(overlong));
	CHECK(!knob_text_label_valid(surrogate));
	CHECK(!knob_text_label_valid(truncated));
}

static void test_copy_label_clears_on_invalid_source(void)
{
	char dest[KNOB_TEXT_LABEL_LEN];
	char len32[33];

	memset(len32, 'a', 32);
	len32[32] = '\0';

	memset(dest, 0x55, sizeof(dest));
	knob_text_copy_label(dest, NULL);
	for (size_t i = 0; i < sizeof(dest); i++) {
		CHECK_EQ(dest[i], 0);
	}

	memset(dest, 0x55, sizeof(dest));
	knob_text_copy_label(dest, "");
	for (size_t i = 0; i < sizeof(dest); i++) {
		CHECK_EQ(dest[i], 0);
	}

	memset(dest, 0x55, sizeof(dest));
	knob_text_copy_label(dest, len32);
	for (size_t i = 0; i < sizeof(dest); i++) {
		CHECK_EQ(dest[i], 0);
	}
}

static void test_copy_label_copies_and_zero_fills(void)
{
	char dest[KNOB_TEXT_LABEL_LEN];
	const char expected[] = { 'a', 'b', 'c', 0 };

	memset(dest, 0x55, sizeof(dest));
	knob_text_copy_label(dest, "abc");
	CHECK(bytes_eq(dest, expected, sizeof(expected)));
	for (size_t i = sizeof(expected); i < sizeof(dest); i++) {
		CHECK_EQ(dest[i], 0);
	}
}

static void test_copy_label_max_length_31(void)
{
	char src[32];
	char dest[KNOB_TEXT_LABEL_LEN];

	memset(src, 'z', 31);
	src[31] = '\0';

	memset(dest, 0x55, sizeof(dest));
	knob_text_copy_label(dest, src);
	for (size_t i = 0; i < 31; i++) {
		CHECK_EQ(dest[i], 'z');
	}
	CHECK_EQ(dest[31], 0);
}

static void test_icon_valid_bounds(void)
{
	CHECK(!knob_text_icon_valid(0x0000U));
	CHECK(!knob_text_icon_valid(0xF100U));
	CHECK(knob_text_icon_valid(0xF101U));
	CHECK(knob_text_icon_valid(0xF11CU));
	CHECK(knob_text_icon_valid(0xF1B4U));
	CHECK(!knob_text_icon_valid(0xF1B5U));
	CHECK(!knob_text_icon_valid(0xFFFFFFFFU));
}

static void test_icon_or_default(void)
{
	CHECK_EQ(KNOB_TEXT_ICON_MIN, 0xF101U);
	CHECK_EQ(KNOB_TEXT_ICON_MAX, 0xF1B4U);
	CHECK_EQ(KNOB_TEXT_ICON_DEFAULT, 0xF11CU);
	CHECK(knob_text_icon_valid(KNOB_TEXT_ICON_DEFAULT));

	CHECK_EQ(knob_text_icon_or_default(0xF101U), 0xF101U);
	CHECK_EQ(knob_text_icon_or_default(0xF1B4U), 0xF1B4U);
	CHECK_EQ(knob_text_icon_or_default(0xF11CU), 0xF11CU);
	CHECK_EQ(knob_text_icon_or_default(0xF100U), KNOB_TEXT_ICON_DEFAULT);
	CHECK_EQ(knob_text_icon_or_default(0xF1B5U), KNOB_TEXT_ICON_DEFAULT);
	CHECK_EQ(knob_text_icon_or_default(0U), KNOB_TEXT_ICON_DEFAULT);
}

static void test_encode_utf8_ascii(void)
{
	char out[5];
	const char expected[] = { 'A', 0 };

	memset(out, 0x7F, sizeof(out));
	knob_text_encode_utf8('A', out);
	CHECK_EQ(out[0], 'A');
	CHECK_EQ(out[1], 0);
	CHECK(bytes_eq(out, expected, sizeof(expected)));
}

static void test_encode_utf8_two_byte(void)
{
	char out[5];
	const char expected[] = { (char)0xC2, (char)0xA2, 0 };

	memset(out, 0x7F, sizeof(out));
	knob_text_encode_utf8(0x00A2U, out);
	CHECK(bytes_eq(out, expected, sizeof(expected)));
}

static void test_encode_utf8_three_byte(void)
{
	char out[5];
	const char expected[] = { (char)0xE2, (char)0x82, (char)0xAC, 0 };

	memset(out, 0x7F, sizeof(out));
	knob_text_encode_utf8(0x20ACU, out);
	CHECK(bytes_eq(out, expected, sizeof(expected)));
}

static void test_encode_utf8_four_byte(void)
{
	char out[5];
	const char expected[] = { (char)0xF0, (char)0x9F, (char)0x98, (char)0x80, 0 };

	memset(out, 0x7F, sizeof(out));
	knob_text_encode_utf8(0x1F600U, out);
	CHECK(bytes_eq(out, expected, sizeof(expected)));
}

static void test_encode_utf8_layer_icon_default_fallback(void)
{
	char out[5];
	/* U+F11C: EF 84 9C */
	const char expected_default[] = { (char)0xEF, (char)0x84, (char)0x9C, 0 };
	/* U+F101: EF 84 81 */
	const char expected_icon[] = { (char)0xEF, (char)0x84, (char)0x81, 0 };

	memset(out, 0x7F, sizeof(out));
	knob_text_encode_utf8(knob_text_icon_or_default(0x1234U), out);
	CHECK(bytes_eq(out, expected_default, sizeof(expected_default)));

	memset(out, 0x7F, sizeof(out));
	knob_text_encode_utf8(knob_text_icon_or_default(0xF101U), out);
	CHECK(bytes_eq(out, expected_icon, sizeof(expected_icon)));
}

int main(void)
{
	test_utf8_valid_ascii();
	test_utf8_valid_two_byte();
	test_utf8_valid_three_byte();
	test_utf8_valid_four_byte();
	test_utf8_valid_rejects_truncated();
	test_utf8_valid_rejects_bad_continuation();
	test_utf8_valid_rejects_invalid_lead_bytes();
	test_utf8_valid_mixed_sequence();
	test_label_valid_basic();
	test_label_valid_length_boundaries();
	test_label_valid_embedded_nul();
	test_label_valid_rejects_bad_utf8();
	test_copy_label_clears_on_invalid_source();
	test_copy_label_copies_and_zero_fills();
	test_copy_label_max_length_31();
	test_icon_valid_bounds();
	test_icon_or_default();
	test_encode_utf8_ascii();
	test_encode_utf8_two_byte();
	test_encode_utf8_three_byte();
	test_encode_utf8_four_byte();
	test_encode_utf8_layer_icon_default_fallback();

	TEST_RETURN();
}
