# Copyright (c) 2022-2023 XiNGRZ
# SPDX-License-Identifier: MIT

CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2 -g
ZMK_INCLUDE ?= $(if $(wildcard $(HOME)/hw75-zmk-build/zmk/app/include),$(HOME)/hw75-zmk-build/zmk/app/include,../../zmk/app/include)
CPPFLAGS += -I../../config/models/include -I../../config/app/include -I../../config/boards/arm/hw75_dynamic/app/include $(if $(wildcard $(ZMK_INCLUDE)),-isystem $(ZMK_INCLUDE))
LDLIBS ?= -lm
MODEL_DIR := ../../config/models

TESTS := $(wildcard test_*.c)
BINS := $(patsubst test_%.c,build/test_%,$(TESTS))

.PHONY: all test clean

all: test

test: $(BINS)
	@set -e; for t in $(BINS); do echo "=== $$t"; ./$$t; done

build/test_%: test_%.c test.h $(wildcard $(MODEL_DIR)/%.c) | build
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ test_$*.c $(wildcard $(MODEL_DIR)/$*.c) $(LDLIBS)

build:
	mkdir -p build

clean:
	rm -rf build
