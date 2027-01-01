/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define KNOB_TEXT_LABEL_LEN 32U

#define KNOB_TEXT_ICON_MIN 0xF101U
#define KNOB_TEXT_ICON_MAX 0xF1B4U
#define KNOB_TEXT_ICON_DEFAULT 0xF11CU

#define KNOB_TEXT_ICON_VALID(cp) ((cp) >= KNOB_TEXT_ICON_MIN && (cp) <= KNOB_TEXT_ICON_MAX)

bool knob_text_utf8_valid(const char *text, size_t len);
bool knob_text_label_valid(const char *label);
void knob_text_copy_label(char dest[KNOB_TEXT_LABEL_LEN], const char *src);

bool knob_text_icon_valid(uint32_t icon);
uint32_t knob_text_icon_or_default(uint32_t icon);

void knob_text_encode_utf8(uint32_t codepoint, char out[5]);
