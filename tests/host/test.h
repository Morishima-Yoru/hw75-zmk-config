/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>

static int test_failures;

#define CHECK(cond)                                                                                \
	do {                                                                                       \
		if (!(cond)) {                                                                     \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);            \
			test_failures++;                                                           \
		}                                                                                  \
	} while (0)

#define CHECK_EQ(actual, expected)                                                                 \
	do {                                                                                       \
		long long actual_ = (long long)(actual);                                           \
		long long expected_ = (long long)(expected);                                       \
		if (actual_ != expected_) {                                                        \
			fprintf(stderr, "FAIL %s:%d: %s == %s (got %lld, expected %lld)\n",        \
				__FILE__, __LINE__, #actual, #expected, actual_, expected_);       \
			test_failures++;                                                           \
		}                                                                                  \
	} while (0)

#define CHECK_NEAR(actual, expected, tolerance)                                                    \
	do {                                                                                       \
		double actual_ = (double)(actual);                                                 \
		double expected_ = (double)(expected);                                             \
		double tolerance_ = (double)(tolerance);                                           \
		if (!(fabs(actual_ - expected_) <= tolerance_)) {                                  \
			fprintf(stderr, "FAIL %s:%d: %s == %s (got %f, expected %f)\n", __FILE__,  \
				__LINE__, #actual, #expected, actual_, expected_);                 \
			test_failures++;                                                           \
		}                                                                                  \
	} while (0)

#define CHECK_STR_EQ(actual, expected)                                                             \
	do {                                                                                       \
		const char *actual_ = (actual);                                                    \
		const char *expected_ = (expected);                                                \
		if (actual_ == NULL || expected_ == NULL || strcmp(actual_, expected_) != 0) {      \
			fprintf(stderr, "FAIL %s:%d: %s == %s (got \"%s\", expected \"%s\")\n",     \
				__FILE__, __LINE__, #actual, #expected,                            \
				actual_ != NULL ? actual_ : "(null)",                              \
				expected_ != NULL ? expected_ : "(null)");                         \
			test_failures++;                                                           \
		}                                                                                  \
	} while (0)

#define TEST_RETURN()                                                                              \
	do {                                                                                       \
		if (test_failures != 0) {                                                          \
			fprintf(stderr, "%d check(s) failed\n", test_failures);                    \
			return 1;                                                                  \
		}                                                                                  \
		printf("OK\n");                                                                    \
		return 0;                                                                          \
	} while (0)
