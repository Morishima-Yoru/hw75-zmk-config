# Copyright (c) 2022-2023 XiNGRZ
# SPDX-License-Identifier: MIT

# handler - fn-state

zephyr_library_sources(handler_fn_state.c)
zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)

# handler - key-typed

zephyr_library_sources(handler_key_typed.c)
zephyr_library_include_directories(${BOARD_DIR}/app/include)
