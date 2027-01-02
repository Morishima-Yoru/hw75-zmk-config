# Pure model index

Pure C11 modules under `config/models/` with headers in `config/models/include/app/`
and host tests in `tests/host/test_<stem>.c`. The adapter in `config/` keeps the
hardware, locking, logging, and persisted-format compatibility. New models must be
registered in `config/models/CMakeLists.txt`.

| Model | Role |
| --- | --- |
| `eink_state_model` | E-ink shadow frame, persisted record header/CRC, full and region updates. |
| `indicator_effect` | Indicator RGB frame from settings, time, and active state. |
| `indicator_settings` | Indicator settings validation, normalization, and versioned decode. |
| `key_press_model` | LVGL key short/long press state machine. |
| `knob_indicator_model` | Knob indicator visibility and pixel geometry from motor angle. |
| `knob_layout` | Knob layer order/disabled validation, set, and v1/v2 migration. |
| `knob_settings` | Knob layout/preference decode, migration, keycode validity, atomic update. |
| `knob_text` | Label UTF-8 validation/copy and icon codepoint validation/encoding. |
| `led_strip_remap_model` | LED remap validation, update, compose, and indicator set/clear. |
| `pet_model` | Typing-heat pet animation state. |
| `qmk_keycode` | QMK keycode to ZMK keycode/mouse action decoding. |
| `screen_config_model` | Screen config clamping, persisted decode, effective page, update diff. |
| `screen_pages` | Screen page order/disabled flags, page resolution and stepping. |
| `screen_power_model` | Screen idle timeout, blank and wake transitions. |
| `slip_frame` | SLIP byte encode/decode state machine. |
| `ssd16xx_window` | SSD16xx window validation, scan-mode address math, parameter encoding. |
| `sw_rotate_model` | Software display rotation and startup reveal state. |
| `typing_heat` | Shared typing-heat decay model used by VU and pet models. |
| `usb_comm_frame` | USB comm frame accumulation into a fixed buffer. |
| `usb_comm_tx` | USB comm HID report chunking. |
| `vu_meter_model` | Typing heat, peak, and WPM window buckets. |
| `vu_style_render` | VU style program validation and rendering. |

## Persisted formats and ABI invariants

- `indicator_settings`: legacy record 3 bytes, old record 8 bytes, v2 record 10 bytes
  (`version` byte first). Decode accepts exact sizes only and rejects unsupported
  versions. Out-of-range values normalize to defaults (hue > 359, saturation > 100,
  effect > max, brightness > 255).
- `knob_layout`: versions 1 (legacy), 2, and 3 (current). Invalid order/disabled
  entries fail validation; migration maps the legacy keybind slot into the current
  layer space.
- `knob_settings`: pref records are 28 bytes (v1), 36 bytes (v2), and 72 bytes
  (current `struct knob_pref`). `struct knob_pref.mode` is `uint8_t` to match the
  short-enum persisted ABI (`KNOB_SETTINGS_MODE_MAX` must equal `KNOB_SWITCH`).
  During v1/v2 pref migration every record starts from its target layer's pristine
  default; when several records target the same layer, the last active record wins.
  `knob_settings_pref_update` is atomic: invalid input leaves the pref untouched;
  `update.preserve_active` commits the fields without activating the pref.
- `eink_state_model`: persisted record is a 24-byte header followed by
  `width / 8 * height` frame bytes. Header layout (little-endian): bytes 0-3 magic
  `"EINK"`, byte 4 version 1, byte 5 flags (bit 0 invert, bit 1 dither), bytes 6-7
  width, bytes 8-9 height, bytes 10-11 threshold, bytes 12-15 id, bytes 16-19
  reserved zero, bytes 20-23 CRC32 over bytes 0-19 and the frame. Load rejects
  unknown flags, geometry mismatches, non-zero reserved bytes, and CRC mismatches,
  clearing `present` without changing `info`. Region updates require `x` and
  `width` multiples of 8 and fitting bounds; a previous image is not required.
  The adapter stores the record at settings key `app/eink/image`.
- `screen_config_model`: persisted records decode only at exact expected sizes; an
  unavailable current page resolves to the first enabled page.
- `led_strip_remap_model`: pixels are opaque bytes of caller-supplied `pixel_size`
  (1 to `LED_STRIP_REMAP_MAX_PIXEL_SIZE`, currently 4). The target build has
  `CONFIG_LED_STRIP_RGB_SCRATCH=y`, so `struct led_rgb` is 4 bytes; the driver passes
  `sizeof(struct led_rgb)` and asserts it fits. Validation order: chain length,
  map length, NULL pointers, map index range, indicator index range. Duplicate map
  indices are updated in order (last wins). Compose copies the mapped frame, then
  overlays indicators in order (later indicators overwrite earlier ones).
- `ssd16xx_window`: validation order is pitch/width, pitch supported, y+height,
  x+width, height alignment, y alignment, scan mode (`0x05` XIYDY or `0x06` XDYIY).
  Address math relies on signed `int` division/promotion behaviour; `encode_param`
  writes 8-bit or 16-bit little-endian values and returns 0 for other widths.
- `sw_rotate_model`: init rejects `src_width != dst_height` (width mismatch, checked
  first) and `src_height != dst_width` (height mismatch). `write` rejects NULL
  pointers, `pitch != width`, `width % 8 != 0`, or a short buffer; the caller commits
  reveal only after a successful display write.
