/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <app/knob_text.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

bool knob_text_utf8_valid(const char *text, size_t len)
{
	size_t i = 0;

	while (i < len) {
		uint8_t c = (uint8_t)text[i];
		size_t extra;

		if (c < 0x80) {
			i++;
			continue;
		} else if ((c & 0xE0) == 0xC0) {
			if (c < 0xC2) {
				return false;
			}
			extra = 1;
		} else if ((c & 0xF0) == 0xE0) {
			extra = 2;
		} else if ((c & 0xF8) == 0xF0) {
			if (c > 0xF4) {
				return false;
			}
			extra = 3;
		} else {
			return false;
		}

		if (i + extra >= len) {
			return false;
		}
		for (size_t j = 1; j <= extra; j++) {
			if (((uint8_t)text[i + j] & 0xC0) != 0x80) {
				return false;
			}
		}

		if (c == 0xE0 && (uint8_t)text[i + 1] < 0xA0) {
			return false;
		}
		if (c == 0xED && (uint8_t)text[i + 1] >= 0xA0) {
			return false;
		}
		if (c == 0xF0 && (uint8_t)text[i + 1] < 0x90) {
			return false;
		}
		if (c == 0xF4 && (uint8_t)text[i + 1] >= 0x90) {
			return false;
		}

		i += extra + 1;
	}

	return true;
}

bool knob_text_label_valid(const char *label)
{
	size_t len = 0;

	if (label == NULL) {
		return false;
	}

	while (len < KNOB_TEXT_LABEL_LEN && label[len] != '\0') {
		len++;
	}

	if (len == 0 || len >= KNOB_TEXT_LABEL_LEN) {
		return false;
	}

	return knob_text_utf8_valid(label, len);
}

void knob_text_copy_label(char dest[KNOB_TEXT_LABEL_LEN], const char *src)
{
	size_t len = 0;

	memset(dest, 0, KNOB_TEXT_LABEL_LEN);
	if (src == NULL || !knob_text_label_valid(src)) {
		return;
	}

	while (len < KNOB_TEXT_LABEL_LEN - 1 && src[len] != '\0') {
		len++;
	}
	memcpy(dest, src, len);
}

bool knob_text_icon_valid(uint32_t icon)
{
	return icon >= KNOB_TEXT_ICON_MIN && icon <= KNOB_TEXT_ICON_MAX;
}

uint32_t knob_text_icon_or_default(uint32_t icon)
{
	return knob_text_icon_valid(icon) ? icon : KNOB_TEXT_ICON_DEFAULT;
}

void knob_text_encode_utf8(uint32_t codepoint, char out[5])
{
	if (codepoint < 0x80) {
		out[0] = (char)codepoint;
		out[1] = '\0';
	} else if (codepoint < 0x800) {
		out[0] = (char)(0xC0 | (codepoint >> 6));
		out[1] = (char)(0x80 | (codepoint & 0x3F));
		out[2] = '\0';
	} else if (codepoint < 0x10000) {
		out[0] = (char)(0xE0 | (codepoint >> 12));
		out[1] = (char)(0x80 | ((codepoint >> 6) & 0x3F));
		out[2] = (char)(0x80 | (codepoint & 0x3F));
		out[3] = '\0';
	} else {
		out[0] = (char)(0xF0 | (codepoint >> 18));
		out[1] = (char)(0x80 | ((codepoint >> 12) & 0x3F));
		out[2] = (char)(0x80 | ((codepoint >> 6) & 0x3F));
		out[3] = (char)(0x80 | (codepoint & 0x3F));
		out[4] = '\0';
	}
}
