# Copyright (c) 2022-2023 XiNGRZ
# SPDX-License-Identifier: MIT

CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2 -g
ZMK_APP_INCLUDE := $(HOME)/hw75-zmk-build/zmk/app/include
ZMK_INCLUDE ?= $(if $(wildcard $(ZMK_APP_INCLUDE)),$(ZMK_APP_INCLUDE),../../zmk/app/include)
CPPFLAGS += -I../../config/models/include
CPPFLAGS += -I../../config/app/include
CPPFLAGS += -I../../config/boards/arm/hw75_dynamic/app/include
CPPFLAGS += $(if $(wildcard $(ZMK_INCLUDE)),-isystem $(ZMK_INCLUDE))
LDLIBS ?= -lm
MODEL_DIR := ../../config/models
HEAT_MODEL := $(MODEL_DIR)/typing_heat.c
KNOB_SETTINGS_DEPS := $(MODEL_DIR)/knob_layout.c $(MODEL_DIR)/knob_text.c \
	$(MODEL_DIR)/qmk_keycode.c

TESTS := $(wildcard test_*.c)
BINS := $(patsubst test_%.c,build/test_%,$(TESTS))

.PHONY: all test clean

all: test

test: $(BINS)
	@set -e; for t in $(BINS); do echo "=== $$t"; ./$$t; done

build/test_screen_config_model: $(MODEL_DIR)/screen_pages.c
build/test_vu_meter_model build/test_pet_model: $(HEAT_MODEL)
build/test_knob_settings: $(KNOB_SETTINGS_DEPS)

$(BINS): build/test_%: test_%.c test.h $(MODEL_DIR)/%.c | build
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ test_$*.c $(MODEL_DIR)/$*.c \
		$(if $(filter screen_config_model,$*),$(MODEL_DIR)/screen_pages.c) \
		$(if $(filter vu_meter_model pet_model,$*),$(HEAT_MODEL)) \
		$(if $(filter knob_settings,$*),$(KNOB_SETTINGS_DEPS)) $(LDLIBS)

build:
	mkdir -p build

clean:
	rm -rf build
