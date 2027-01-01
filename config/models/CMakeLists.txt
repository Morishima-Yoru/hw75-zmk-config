# Copyright (c) 2022-2023 XiNGRZ
# SPDX-License-Identifier: MIT

zephyr_include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

zephyr_library_sources_ifdef(CONFIG_BOARD_HW75_DYNAMIC screen_pages.c)
zephyr_library_sources(typing_heat.c)
zephyr_library_sources(vu_meter_model.c)
zephyr_library_sources(indicator_effect.c)
zephyr_library_sources(usb_comm_frame.c)
zephyr_library_sources(usb_comm_tx.c)
zephyr_library_sources(qmk_keycode.c)
zephyr_library_sources_ifdef(CONFIG_BOARD_HW75_DYNAMIC vu_style_render.c)
zephyr_library_sources(pet_model.c)
zephyr_library_sources(knob_layout.c)
zephyr_library_sources(knob_text.c)
zephyr_library_sources(knob_settings.c)
zephyr_library_sources(knob_indicator_model.c)
zephyr_library_sources(screen_power_model.c)
zephyr_library_sources_ifdef(CONFIG_BOARD_HW75_DYNAMIC screen_config_model.c)
zephyr_library_sources(indicator_settings.c)
zephyr_library_sources(slip_frame.c)
zephyr_library_sources(key_press_model.c)
zephyr_library_sources(sw_rotate_model.c)
