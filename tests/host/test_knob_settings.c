/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <app/knob_layout.h>
#include <app/knob_settings.h>
#include <app/knob_text.h>

#include "test.h"

#define TEST_LAYERS 6
#define TEST_LEGACY_LAYERS 5
#define TEST_RAW_MAX 512
#define TEST_TORQUE_COUNT 8

static const float default_torques[TEST_TORQUE_COUNT] = {
	0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f,
};

static bool bytes_eq(const uint8_t *actual, const uint8_t *expected, size_t count)
{
	return memcmp(actual, expected, count) == 0;
}

static bool pref_eq(const struct knob_pref *a, const struct knob_pref *b)
{
	return a->active == b->active && memcmp(a->name, b->name, KNOB_PREF_NAME_LEN) == 0 &&
	       a->mode == b->mode && a->ppr == b->ppr && a->torque_limit == b->torque_limit &&
	       a->key_up == b->key_up && a->key_down == b->key_down &&
	       memcmp(a->label, b->label, KNOB_PREF_LABEL_LEN) == 0 && a->icon == b->icon;
}

static void check_pref(const struct knob_pref *pref, bool active, const char *name, uint8_t mode,
		       int32_t ppr, float torque_limit, uint32_t key_up, uint32_t key_down,
		       const char *label, uint32_t icon)
{
	CHECK_EQ(pref->active, active);
	CHECK_STR_EQ(pref->name, name);
	CHECK_EQ(pref->mode, mode);
	CHECK_EQ(pref->ppr, ppr);
	CHECK_NEAR(pref->torque_limit, torque_limit, 1e-6);
	CHECK_EQ(pref->key_up, key_up);
	CHECK_EQ(pref->key_down, key_down);
	CHECK_STR_EQ(pref->label, label);
	CHECK_EQ(pref->icon, icon);
}

static void put_text(uint8_t *dest, size_t offset, size_t size, const char *text)
{
	size_t len = strlen(text);

	if (len > size) {
		len = size;
	}
	memcpy(dest + offset, text, len);
}

static void put_i32(uint8_t *dest, size_t offset, int32_t value)
{
	memcpy(dest + offset, &value, sizeof(value));
}

static void put_u32(uint8_t *dest, size_t offset, uint32_t value)
{
	memcpy(dest + offset, &value, sizeof(value));
}

static void put_f32(uint8_t *dest, size_t offset, float value)
{
	memcpy(dest + offset, &value, sizeof(value));
}

static void make_default_pref(struct knob_pref *pref, const char *name, uint8_t mode,
			      int32_t ppr, float torque_limit, uint32_t key_up, uint32_t key_down,
			      const char *label, uint32_t icon)
{
	size_t name_len = strlen(name);
	size_t label_len = strlen(label);

	memset(pref, 0, sizeof(*pref));
	if (name_len > KNOB_PREF_NAME_LEN) {
		name_len = KNOB_PREF_NAME_LEN;
	}
	if (label_len > KNOB_PREF_LABEL_LEN) {
		label_len = KNOB_PREF_LABEL_LEN;
	}
	memcpy(pref->name, name, name_len);
	pref->mode = mode;
	pref->ppr = ppr;
	pref->torque_limit = torque_limit;
	pref->key_up = key_up;
	pref->key_down = key_down;
	memcpy(pref->label, label, label_len);
	pref->icon = icon;
}

static void make_default_prefs(struct knob_pref prefs[TEST_LAYERS])
{
	static const char *const names[TEST_LAYERS] = {
		"layer_0", "layer_1", "layer_2", "layer_3", "layer_4", "layer_5",
	};

	for (uint8_t i = 0; i < TEST_LAYERS; i++) {
		make_default_pref(&prefs[i], names[i], (uint8_t)(i % 8), (int32_t)(40 + i),
				  0.5f + (float)i, (uint32_t)(0x04 + i),
				  (uint32_t)(0x10 + i), names[i], KNOB_TEXT_ICON_DEFAULT);
	}
}

static struct knob_pref make_update_pref(bool active, uint8_t mode)
{
	struct knob_pref pref;

	make_default_pref(&pref, "layer_0", mode, 48, 1.0f, 0x04, 0x05, "Default", 0xF110);
	pref.active = active;
	return pref;
}

static struct knob_pref_update make_update(void)
{
	struct knob_pref_update update;

	memset(&update, 0, sizeof(update));
	return update;
}

static void build_layout_record(uint8_t *dest, uint8_t version, const uint8_t *order,
				const uint8_t *disabled, uint8_t count)
{
	dest[0] = version;
	memcpy(dest + 1, order, count);
	memcpy(dest + 1 + count, disabled, count);
}

static void build_current_record(uint8_t out[KNOB_SETTINGS_PREF_SIZE], bool active,
				 const char *name, uint8_t mode, int32_t ppr, float torque_limit,
				 uint32_t key_up, uint32_t key_down, const char *label,
				 uint32_t icon)
{
	memset(out, 0, KNOB_SETTINGS_PREF_SIZE);
	out[0] = active ? 1 : 0;
	put_text(out, 1, KNOB_PREF_NAME_LEN, name);
	out[17] = mode;
	put_i32(out, 20, ppr);
	put_f32(out, 24, torque_limit);
	put_u32(out, 28, key_up);
	put_u32(out, 32, key_down);
	put_text(out, 36, KNOB_PREF_LABEL_LEN, label);
	put_u32(out, 68, icon);
}

static void build_v2_record(uint8_t out[KNOB_SETTINGS_PREF_V2_SIZE], bool active,
			    const char *name, uint8_t mode, int32_t ppr, float torque_limit,
			    uint32_t key_up, uint32_t key_down)
{
	memset(out, 0, KNOB_SETTINGS_PREF_V2_SIZE);
	out[0] = active ? 1 : 0;
	put_text(out, 1, KNOB_PREF_NAME_LEN, name);
	out[17] = mode;
	put_i32(out, 20, ppr);
	put_f32(out, 24, torque_limit);
	put_u32(out, 28, key_up);
	put_u32(out, 32, key_down);
}

static void build_v1_record(uint8_t out[KNOB_SETTINGS_PREF_V1_SIZE], bool active,
			    const char *name, uint8_t mode, int32_t ppr, float torque_limit)
{
	memset(out, 0, KNOB_SETTINGS_PREF_V1_SIZE);
	out[0] = active ? 1 : 0;
	put_text(out, 1, KNOB_PREF_NAME_LEN, name);
	out[17] = mode;
	put_i32(out, 20, ppr);
	put_f32(out, 24, torque_limit);
}

static void test_constants_and_layout(void)
{
	struct knob_pref pref;
	struct knob_settings_pref_v1 v1;
	struct knob_settings_pref_v2 v2;

	CHECK_EQ(KNOB_PREF_NAME_LEN, 16);
	CHECK_EQ(KNOB_PREF_LABEL_LEN, KNOB_TEXT_LABEL_LEN);
	CHECK_EQ(KNOB_SETTINGS_MODE_MAX, 7);
	CHECK_EQ(KNOB_SETTINGS_PREF_V1_SIZE, 28);
	CHECK_EQ(KNOB_SETTINGS_PREF_V2_SIZE, 36);
	CHECK_EQ(KNOB_SETTINGS_PREF_SIZE, 72);

	CHECK_EQ(sizeof(struct knob_settings_pref_v1), KNOB_SETTINGS_PREF_V1_SIZE);
	CHECK_EQ(sizeof(struct knob_settings_pref_v2), KNOB_SETTINGS_PREF_V2_SIZE);
	CHECK_EQ(sizeof(struct knob_pref), KNOB_SETTINGS_PREF_SIZE);

	CHECK_EQ(offsetof(struct knob_pref, active), 0);
	CHECK_EQ(offsetof(struct knob_pref, name), 1);
	CHECK_EQ(offsetof(struct knob_pref, mode), 17);
	CHECK_EQ(offsetof(struct knob_pref, ppr), 20);
	CHECK_EQ(offsetof(struct knob_pref, torque_limit), 24);
	CHECK_EQ(offsetof(struct knob_pref, key_up), 28);
	CHECK_EQ(offsetof(struct knob_pref, key_down), 32);
	CHECK_EQ(offsetof(struct knob_pref, label), 36);
	CHECK_EQ(offsetof(struct knob_pref, icon), 68);

	CHECK_EQ(offsetof(struct knob_settings_pref_v1, active), 0);
	CHECK_EQ(offsetof(struct knob_settings_pref_v1, name), 1);
	CHECK_EQ(offsetof(struct knob_settings_pref_v1, mode), 17);
	CHECK_EQ(offsetof(struct knob_settings_pref_v1, ppr), 20);
	CHECK_EQ(offsetof(struct knob_settings_pref_v1, torque_limit), 24);

	CHECK_EQ(offsetof(struct knob_settings_pref_v2, active), 0);
	CHECK_EQ(offsetof(struct knob_settings_pref_v2, name), 1);
	CHECK_EQ(offsetof(struct knob_settings_pref_v2, mode), 17);
	CHECK_EQ(offsetof(struct knob_settings_pref_v2, ppr), 20);
	CHECK_EQ(offsetof(struct knob_settings_pref_v2, torque_limit), 24);
	CHECK_EQ(offsetof(struct knob_settings_pref_v2, key_up), 28);
	CHECK_EQ(offsetof(struct knob_settings_pref_v2, key_down), 32);

	/* v1 and v2 records are layout-compatible prefixes of the current record. */
	memset(&pref, 0, sizeof(pref));
	memset(&v1, 0, sizeof(v1));
	memset(&v2, 0, sizeof(v2));

	pref.active = true;
	v1.active = true;
	v2.active = true;
	memcpy(pref.name, "layer_0", sizeof("layer_0"));
	memcpy(v1.name, "layer_0", sizeof("layer_0"));
	memcpy(v2.name, "layer_0", sizeof("layer_0"));
	pref.mode = 3;
	v1.mode = 3;
	v2.mode = 3;
	pref.ppr = 48;
	v1.ppr = 48;
	v2.ppr = 48;
	pref.torque_limit = 0.75f;
	v1.torque_limit = 0.75f;
	v2.torque_limit = 0.75f;
	pref.key_up = 0x04;
	v2.key_up = 0x04;
	pref.key_down = 0x05;
	v2.key_down = 0x05;

	CHECK(memcmp(&pref, &v1, sizeof(v1)) == 0);
	CHECK(memcmp(&pref, &v2, sizeof(v2)) == 0);
}

static void test_layout_decode_current(void)
{
	const uint8_t order[TEST_LAYERS] = { 5, 3, 1, 4, 2, 0 };
	const uint8_t disabled[TEST_LAYERS] = { 1, 0, 1, 0, 1, 0 };
	uint8_t data[1 + 2 * TEST_LAYERS];
	uint8_t out_order[TEST_LAYERS] = { 7, 7, 7, 7, 7, 7 };
	uint8_t out_disabled[TEST_LAYERS] = { 7, 7, 7, 7, 7, 7 };
	uint8_t keep = 0xA5;

	build_layout_record(data, KNOB_LAYOUT_VERSION, order, disabled, TEST_LAYERS);

	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_CURRENT);
	CHECK(bytes_eq(out_order, order, sizeof(order)));
	CHECK(bytes_eq(out_disabled, disabled, sizeof(disabled)));
	CHECK_EQ(keep, 0xA5);

	/* keep_layer is optional. */
	memset(out_order, 7, sizeof(out_order));
	memset(out_disabled, 7, sizeof(out_disabled));
	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, NULL),
		 KNOB_SETTINGS_LAYOUT_CURRENT);
	CHECK(bytes_eq(out_order, order, sizeof(order)));
	CHECK(bytes_eq(out_disabled, disabled, sizeof(disabled)));
}

static void test_layout_decode_v2_migrate(void)
{
	const uint8_t order_legacy_slot[TEST_LAYERS] = { 0, 1, 2, 3, 4, 5 };
	const uint8_t disabled_legacy_slot[TEST_LAYERS] = { 1, 1, 1, 1, 1, 0 };
	const uint8_t order_fallback[TEST_LAYERS] = { 4, 2, 0, 5, 3, 1 };
	const uint8_t disabled_fallback[TEST_LAYERS] = { 1, 0, 1, 1, 1, 1 };
	const uint8_t expected_disabled_fallback[TEST_LAYERS] = { 1, 0, 1, 1, 1, 1 };
	const uint8_t order_all_disabled[TEST_LAYERS] = { 5, 4, 3, 2, 1, 0 };
	const uint8_t disabled_all_disabled[TEST_LAYERS] = { 1, 1, 1, 1, 1, 1 };
	const uint8_t expected_disabled_all_disabled[TEST_LAYERS] = { 0, 1, 1, 1, 1, 1 };
	uint8_t data[1 + 2 * TEST_LAYERS];
	uint8_t out_order[TEST_LAYERS];
	uint8_t out_disabled[TEST_LAYERS];
	uint8_t keep = 0xA5;

	/* Legacy keybind slot (last layer) is kept when enabled. */
	build_layout_record(data, KNOB_LAYOUT_VERSION_V2, order_legacy_slot,
			    disabled_legacy_slot, TEST_LAYERS);
	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V2);
	CHECK(bytes_eq(out_order, order_legacy_slot, sizeof(order_legacy_slot)));
	CHECK(bytes_eq(out_disabled, disabled_legacy_slot, sizeof(disabled_legacy_slot)));
	CHECK_EQ(keep, 5);

	/* Falls back to the first enabled entry in order when the last is disabled. */
	build_layout_record(data, KNOB_LAYOUT_VERSION_V2, order_fallback, disabled_fallback,
			    TEST_LAYERS);
	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V2);
	CHECK(bytes_eq(out_order, order_fallback, sizeof(order_fallback)));
	CHECK(bytes_eq(out_disabled, expected_disabled_fallback,
		       sizeof(expected_disabled_fallback)));
	CHECK_EQ(keep, 1);

	/* keep_layer may be NULL. */
	memset(out_order, 7, sizeof(out_order));
	memset(out_disabled, 7, sizeof(out_disabled));
	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, NULL),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V2);
	CHECK(bytes_eq(out_order, order_fallback, sizeof(order_fallback)));
	CHECK(bytes_eq(out_disabled, expected_disabled_fallback,
		       sizeof(expected_disabled_fallback)));

	/* All disabled defaults to layer 0. */
	build_layout_record(data, KNOB_LAYOUT_VERSION_V2, order_all_disabled,
			    disabled_all_disabled, TEST_LAYERS);
	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V2);
	CHECK(bytes_eq(out_order, order_all_disabled, sizeof(order_all_disabled)));
	CHECK(bytes_eq(out_disabled, expected_disabled_all_disabled,
		       sizeof(expected_disabled_all_disabled)));
	CHECK_EQ(keep, 0);
}

static void test_layout_decode_v1_migrate(void)
{
	const uint8_t order_a[TEST_LEGACY_LAYERS] = { 3, 1, 4, 0, 2 };
	const uint8_t disabled_a[TEST_LEGACY_LAYERS] = { 1, 1, 1, 0, 1 };
	const uint8_t expected_order_a[TEST_LAYERS] = { 3, 1, 4, 0, 2, 5 };
	const uint8_t expected_disabled_a[TEST_LAYERS] = { 1, 1, 1, 0, 1, 1 };
	const uint8_t order_b[TEST_LEGACY_LAYERS] = { 0, 1, 3, 4, 2 };
	const uint8_t disabled_b[TEST_LEGACY_LAYERS] = { 1, 1, 0, 1, 1 };
	const uint8_t expected_order_b[TEST_LAYERS] = { 0, 1, 3, 4, 2, 5 };
	const uint8_t expected_disabled_b[TEST_LAYERS] = { 1, 1, 0, 1, 1, 1 };
	const uint8_t order_all_disabled[TEST_LEGACY_LAYERS] = { 0, 1, 2, 3, 4 };
	const uint8_t disabled_all_disabled[TEST_LEGACY_LAYERS] = { 1, 1, 1, 1, 1 };
	const uint8_t expected_disabled_all_disabled[TEST_LAYERS] = { 0, 1, 1, 1, 1, 1 };
	uint8_t data[1 + 2 * TEST_LEGACY_LAYERS];
	uint8_t out_order[TEST_LAYERS];
	uint8_t out_disabled[TEST_LAYERS];
	uint8_t keep = 0xA5;

	build_layout_record(data, KNOB_LAYOUT_VERSION_LEGACY, order_a, disabled_a,
			    TEST_LEGACY_LAYERS);
	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V1);
	CHECK(bytes_eq(out_order, expected_order_a, sizeof(expected_order_a)));
	CHECK(bytes_eq(out_disabled, expected_disabled_a, sizeof(expected_disabled_a)));
	CHECK_EQ(keep, 3);

	build_layout_record(data, KNOB_LAYOUT_VERSION_LEGACY, order_b, disabled_b,
			    TEST_LEGACY_LAYERS);
	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V1);
	CHECK(bytes_eq(out_order, expected_order_b, sizeof(expected_order_b)));
	CHECK(bytes_eq(out_disabled, expected_disabled_b, sizeof(expected_disabled_b)));
	CHECK_EQ(keep, 2);

	memset(out_order, 7, sizeof(out_order));
	memset(out_disabled, 7, sizeof(out_disabled));
	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, NULL),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V1);
	CHECK(bytes_eq(out_order, expected_order_b, sizeof(expected_order_b)));
	CHECK(bytes_eq(out_disabled, expected_disabled_b, sizeof(expected_disabled_b)));

	build_layout_record(data, KNOB_LAYOUT_VERSION_LEGACY, order_all_disabled,
			    disabled_all_disabled, TEST_LEGACY_LAYERS);
	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V1);
	CHECK(bytes_eq(out_order, order_all_disabled, sizeof(order_all_disabled)));
	CHECK(out_order[TEST_LEGACY_LAYERS] == 5);
	CHECK(bytes_eq(out_disabled, expected_disabled_all_disabled,
		       sizeof(expected_disabled_all_disabled)));
	CHECK_EQ(keep, 0);
}

static void test_layout_decode_smaller_layer_counts(void)
{
	const uint8_t order_current[3] = { 2, 0, 1 };
	const uint8_t disabled_current[3] = { 0, 1, 0 };
	const uint8_t order_v2[3] = { 2, 1, 0 };
	const uint8_t disabled_v2[3] = { 1, 1, 0 };
	const uint8_t expected_disabled_v2[3] = { 1, 1, 0 };
	const uint8_t order_v1[2] = { 1, 0 };
	const uint8_t disabled_v1[2] = { 0, 1 };
	const uint8_t expected_order_v1[3] = { 1, 0, 2 };
	const uint8_t expected_disabled_v1[3] = { 0, 1, 1 };
	const uint8_t order_v1_single[1] = { 0 };
	const uint8_t disabled_v1_single[1] = { 0 };
	const uint8_t expected_disabled_v1_single[2] = { 0, 1 };
	uint8_t data[1 + 2 * 3];
	uint8_t out_order[3];
	uint8_t out_disabled[3];
	uint8_t keep = 0xA5;

	build_layout_record(data, KNOB_LAYOUT_VERSION, order_current, disabled_current, 3);
	CHECK_EQ(knob_settings_layout_decode(data, 1 + 2 * 3, out_order, out_disabled, 3, 2,
					     &keep),
		 KNOB_SETTINGS_LAYOUT_CURRENT);
	CHECK(bytes_eq(out_order, order_current, sizeof(order_current)));
	CHECK(bytes_eq(out_disabled, disabled_current, sizeof(disabled_current)));

	build_layout_record(data, KNOB_LAYOUT_VERSION_V2, order_v2, disabled_v2, 3);
	CHECK_EQ(knob_settings_layout_decode(data, 1 + 2 * 3, out_order, out_disabled, 3, 2,
					     &keep),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V2);
	CHECK(bytes_eq(out_order, order_v2, sizeof(order_v2)));
	CHECK(bytes_eq(out_disabled, expected_disabled_v2, sizeof(expected_disabled_v2)));
	CHECK_EQ(keep, 2);

	build_layout_record(data, KNOB_LAYOUT_VERSION_LEGACY, order_v1, disabled_v1, 2);
	CHECK_EQ(knob_settings_layout_decode(data, 1 + 2 * 2, out_order, out_disabled, 3, 2,
					     &keep),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V1);
	CHECK(bytes_eq(out_order, expected_order_v1, sizeof(expected_order_v1)));
	CHECK(bytes_eq(out_disabled, expected_disabled_v1, sizeof(expected_disabled_v1)));
	CHECK_EQ(keep, 0);

	/* One legacy layer grows to two. */
	build_layout_record(data, KNOB_LAYOUT_VERSION_LEGACY, order_v1_single,
			    disabled_v1_single, 1);
	CHECK_EQ(knob_settings_layout_decode(data, 1 + 2 * 1, out_order, out_disabled, 2, 1,
					     &keep),
		 KNOB_SETTINGS_LAYOUT_MIGRATED_V1);
	CHECK_EQ(out_order[0], 0);
	CHECK_EQ(out_order[1], 1);
	CHECK(bytes_eq(out_disabled, expected_disabled_v1_single,
		       sizeof(expected_disabled_v1_single)));
	CHECK_EQ(keep, 0);
}

static void test_layout_decode_invalid_size(void)
{
	const uint8_t order[TEST_LAYERS] = { 0, 1, 2, 3, 4, 5 };
	const uint8_t disabled[TEST_LAYERS] = { 0, 0, 0, 0, 0, 0 };
	const uint8_t sentinel[TEST_LAYERS] = { 7, 7, 7, 7, 7, 7 };
	const size_t invalid_sizes[] = { 0, 1, 2, 5, 10, 12, 14, 15, 32 };
	uint8_t data[32];
	uint8_t out_order[TEST_LAYERS];
	uint8_t out_disabled[TEST_LAYERS];
	uint8_t keep;

	memset(data, 0, sizeof(data));
	build_layout_record(data, KNOB_LAYOUT_VERSION, order, disabled, TEST_LAYERS);

	for (size_t i = 0; i < sizeof(invalid_sizes) / sizeof(invalid_sizes[0]); i++) {
		memcpy(out_order, sentinel, sizeof(sentinel));
		memcpy(out_disabled, sentinel, sizeof(sentinel));
		keep = 0x5A;

		CHECK_EQ(knob_settings_layout_decode(data, invalid_sizes[i], out_order,
						     out_disabled, TEST_LAYERS,
						     TEST_LEGACY_LAYERS, &keep),
			 KNOB_SETTINGS_LAYOUT_INVALID_SIZE);
		CHECK(bytes_eq(out_order, sentinel, sizeof(sentinel)));
		CHECK(bytes_eq(out_disabled, sentinel, sizeof(sentinel)));
		CHECK_EQ(keep, 0x5A);
	}
}

static void expect_layout_invalid_data(const uint8_t *data, size_t len)
{
	const uint8_t sentinel[TEST_LAYERS] = { 7, 7, 7, 7, 7, 7 };
	uint8_t out_order[TEST_LAYERS] = { 7, 7, 7, 7, 7, 7 };
	uint8_t out_disabled[TEST_LAYERS] = { 7, 7, 7, 7, 7, 7 };
	uint8_t keep = 0x5A;

	CHECK_EQ(knob_settings_layout_decode(data, len, out_order, out_disabled, TEST_LAYERS,
					     TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_INVALID_DATA);
	CHECK(bytes_eq(out_order, sentinel, sizeof(sentinel)));
	CHECK(bytes_eq(out_disabled, sentinel, sizeof(sentinel)));
	CHECK_EQ(keep, 0x5A);
}

static void test_layout_decode_invalid_data(void)
{
	const uint8_t valid_order[TEST_LAYERS] = { 0, 1, 2, 3, 4, 5 };
	const uint8_t valid_disabled[TEST_LAYERS] = { 0, 0, 0, 0, 0, 0 };
	const uint8_t duplicate_order[TEST_LAYERS] = { 0, 1, 2, 2, 4, 5 };
	const uint8_t range_order[TEST_LAYERS] = { 0, 1, 2, 3, 4, 6 };
	const uint8_t bad_disabled[TEST_LAYERS] = { 0, 0, 2, 0, 0, 0 };
	const uint8_t legacy_valid_order[TEST_LEGACY_LAYERS] = { 0, 1, 2, 3, 4 };
	const uint8_t legacy_valid_disabled[TEST_LEGACY_LAYERS] = { 0, 0, 0, 0, 0 };
	const uint8_t legacy_duplicate_order[TEST_LEGACY_LAYERS] = { 0, 0, 1, 2, 3 };
	const uint8_t legacy_range_order[TEST_LEGACY_LAYERS] = { 0, 1, 2, 3, 5 };
	const uint8_t legacy_bad_disabled[TEST_LEGACY_LAYERS] = { 0, 0, 2, 0, 0 };
	uint8_t data[1 + 2 * TEST_LAYERS];

	/* Current-size record with an unknown version. */
	build_layout_record(data, 0, valid_order, valid_disabled, TEST_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LAYERS);
	build_layout_record(data, KNOB_LAYOUT_VERSION_LEGACY, valid_order, valid_disabled,
			    TEST_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LAYERS);
	build_layout_record(data, 4, valid_order, valid_disabled, TEST_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LAYERS);

	/* Current-size record with invalid entries. */
	build_layout_record(data, KNOB_LAYOUT_VERSION, duplicate_order, valid_disabled,
			    TEST_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LAYERS);
	build_layout_record(data, KNOB_LAYOUT_VERSION, range_order, valid_disabled,
			    TEST_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LAYERS);
	build_layout_record(data, KNOB_LAYOUT_VERSION, valid_order, bad_disabled, TEST_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LAYERS);

	/* V2 record with invalid entries. */
	build_layout_record(data, KNOB_LAYOUT_VERSION_V2, duplicate_order, valid_disabled,
			    TEST_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LAYERS);
	build_layout_record(data, KNOB_LAYOUT_VERSION_V2, valid_order, bad_disabled,
			    TEST_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LAYERS);

	/* Legacy-size record with an unknown version or invalid entries. */
	build_layout_record(data, KNOB_LAYOUT_VERSION, legacy_valid_order,
			    legacy_valid_disabled, TEST_LEGACY_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LEGACY_LAYERS);
	build_layout_record(data, KNOB_LAYOUT_VERSION_V2, legacy_valid_order,
			    legacy_valid_disabled, TEST_LEGACY_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LEGACY_LAYERS);
	build_layout_record(data, KNOB_LAYOUT_VERSION_LEGACY, legacy_duplicate_order,
			    legacy_valid_disabled, TEST_LEGACY_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LEGACY_LAYERS);
	build_layout_record(data, KNOB_LAYOUT_VERSION_LEGACY, legacy_range_order,
			    legacy_valid_disabled, TEST_LEGACY_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LEGACY_LAYERS);
	build_layout_record(data, KNOB_LAYOUT_VERSION_LEGACY, legacy_valid_order,
			    legacy_bad_disabled, TEST_LEGACY_LAYERS);
	expect_layout_invalid_data(data, 1 + 2 * TEST_LEGACY_LAYERS);
}

static void test_layout_decode_invalid_args(void)
{
	const uint8_t order[TEST_LAYERS] = { 0, 1, 2, 3, 4, 5 };
	const uint8_t disabled[TEST_LAYERS] = { 0, 0, 0, 0, 0, 0 };
	const uint8_t sentinel[TEST_LAYERS] = { 7, 7, 7, 7, 7, 7 };
	uint8_t data[1 + 2 * TEST_LAYERS];
	uint8_t out_order[TEST_LAYERS] = { 7, 7, 7, 7, 7, 7 };
	uint8_t out_disabled[TEST_LAYERS] = { 7, 7, 7, 7, 7, 7 };
	uint8_t keep = 0x5A;

	build_layout_record(data, KNOB_LAYOUT_VERSION, order, disabled, TEST_LAYERS);

	CHECK_EQ(knob_settings_layout_decode(NULL, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_INVALID_SIZE);
	CHECK(bytes_eq(out_order, sentinel, sizeof(sentinel)));
	CHECK(bytes_eq(out_disabled, sentinel, sizeof(sentinel)));
	CHECK_EQ(keep, 0x5A);

	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), NULL, out_disabled,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_INVALID_SIZE);
	CHECK(bytes_eq(out_disabled, sentinel, sizeof(sentinel)));
	CHECK_EQ(keep, 0x5A);

	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, NULL,
					     TEST_LAYERS, TEST_LEGACY_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_INVALID_SIZE);
	CHECK(bytes_eq(out_order, sentinel, sizeof(sentinel)));
	CHECK_EQ(keep, 0x5A);

	/* Invalid layer counts. */
	CHECK_EQ(knob_settings_layout_decode(data, 1, out_order, out_disabled, 0, 0, &keep),
		 KNOB_SETTINGS_LAYOUT_INVALID_SIZE);
	CHECK(bytes_eq(out_order, sentinel, sizeof(sentinel)));
	CHECK_EQ(keep, 0x5A);

	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled,
					     TEST_LAYERS, TEST_LAYERS, &keep),
		 KNOB_SETTINGS_LAYOUT_INVALID_SIZE);
	CHECK_EQ(knob_settings_layout_decode(data, sizeof(data), out_order, out_disabled, 5, 6,
					     &keep),
		 KNOB_SETTINGS_LAYOUT_INVALID_SIZE);
	CHECK(bytes_eq(out_order, sentinel, sizeof(sentinel)));
	CHECK(bytes_eq(out_disabled, sentinel, sizeof(sentinel)));
	CHECK_EQ(keep, 0x5A);
}

static void test_prefs_decode_current(void)
{
	struct knob_pref prefs[TEST_LAYERS];
	struct knob_pref defaults[TEST_LAYERS];
	uint8_t data[TEST_LAYERS * KNOB_SETTINGS_PREF_SIZE];

	make_default_prefs(prefs);
	memcpy(defaults, prefs, sizeof(defaults));
	memset(data, 0, sizeof(data));

	build_current_record(data + 0 * KNOB_SETTINGS_PREF_SIZE, true, "layer_0", 3, 48, 1.25f,
			     0x04, 0xAA, "Hello", 0xF110);
	/* Inactive records must be skipped even with otherwise valid fields. */
	for (uint8_t i = 1; i < TEST_LAYERS; i++) {
		build_current_record(data + i * KNOB_SETTINGS_PREF_SIZE, false, "ignored",
				     (uint8_t)(i + 1), 99, 9.0f, 0x05, 0x06, "Ignored", 0xF101);
	}

	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, TEST_LAYERS,
					    TEST_LEGACY_LAYERS, false),
		 KNOB_SETTINGS_PREFS_CURRENT);
	check_pref(&prefs[0], true, "layer_0", 3, 48, 1.25f, 0x04, 0xAA, "Hello", 0xF110);
	for (uint8_t i = 1; i < TEST_LAYERS; i++) {
		CHECK(pref_eq(&prefs[i], &defaults[i]));
	}
}

static void test_prefs_decode_current_invalid_fields(void)
{
	struct knob_pref prefs[TEST_LAYERS];
	struct knob_pref defaults[TEST_LAYERS];
	uint8_t data[TEST_LAYERS * KNOB_SETTINGS_PREF_SIZE];

	make_default_prefs(prefs);
	memcpy(defaults, prefs, sizeof(defaults));
	memset(data, 0, sizeof(data));

	/* Mode 0, ppr 1 and keycode 0 are valid boundaries. */
	build_current_record(data + 0 * KNOB_SETTINGS_PREF_SIZE, true, "ignored", 0, 1, 0.0f,
			     0x00, 0x00, "", 0);
	/* Invalid mode/ppr/keys/label/icon keep the default values. */
	build_current_record(data + 1 * KNOB_SETTINGS_PREF_SIZE, true, "layer_1", 9, -5, 2.5f,
			     0x01, 0x00, "", 0);

	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, TEST_LAYERS,
					    TEST_LEGACY_LAYERS, false),
		 KNOB_SETTINGS_PREFS_CURRENT);

	check_pref(&prefs[0], true, "layer_0", 0, 1, 0.0f, 0, 0, "layer_0",
		   KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[1], true, "layer_1", 1, 41, 2.5f, 0x05, 0, "layer_1",
		   KNOB_TEXT_ICON_DEFAULT);
	for (uint8_t i = 2; i < TEST_LAYERS; i++) {
		CHECK(pref_eq(&prefs[i], &defaults[i]));
	}
}

static void test_prefs_decode_current_mouse_flag(void)
{
	struct knob_pref prefs[TEST_LAYERS];
	uint8_t data[TEST_LAYERS * KNOB_SETTINGS_PREF_SIZE];

	make_default_prefs(prefs);
	memset(data, 0, sizeof(data));
	build_current_record(data + 2 * KNOB_SETTINGS_PREF_SIZE, true, "layer_2",
			     KNOB_SETTINGS_MODE_MAX, 1, 0.25f, 0xD1, 0xD2, "Mouse", 0xF1B4);

	/* Mouse keycodes are rejected unless allowed, keeping the default keys. */
	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, TEST_LAYERS,
					    TEST_LEGACY_LAYERS, false),
		 KNOB_SETTINGS_PREFS_CURRENT);
	check_pref(&prefs[2], true, "layer_2", KNOB_SETTINGS_MODE_MAX, 1, 0.25f, 0x06, 0x12,
		   "Mouse", 0xF1B4);

	make_default_prefs(prefs);
	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, TEST_LAYERS,
					    TEST_LEGACY_LAYERS, true),
		 KNOB_SETTINGS_PREFS_CURRENT);
	check_pref(&prefs[2], true, "layer_2", KNOB_SETTINGS_MODE_MAX, 1, 0.25f, 0xD1, 0xD2,
		   "Mouse", 0xF1B4);
}

static void test_prefs_decode_v2_name_match(void)
{
	struct knob_pref prefs[TEST_LAYERS];
	struct knob_pref defaults[TEST_LAYERS];
	uint8_t data[TEST_LAYERS * KNOB_SETTINGS_PREF_V2_SIZE];

	make_default_prefs(prefs);
	memcpy(defaults, prefs, sizeof(defaults));
	memset(data, 0, sizeof(data));

	build_v2_record(data + 0 * KNOB_SETTINGS_PREF_V2_SIZE, true, "layer_3", 2, 100, 1.75f,
			0x04, 0x05);
	build_v2_record(data + 1 * KNOB_SETTINGS_PREF_V2_SIZE, true, "layer_5", 6, 200, 2.25f,
			0xAA, 0xAB);
	build_v2_record(data + 2 * KNOB_SETTINGS_PREF_V2_SIZE, false, "layer_4", 4, 444, 4.0f,
			0x06, 0x07);

	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, TEST_LAYERS,
					    TEST_LEGACY_LAYERS, false),
		 KNOB_SETTINGS_PREFS_MIGRATED_V2);

	check_pref(&prefs[3], true, "layer_3", 2, 100, 1.75f, 0x04, 0x05, "layer_3",
		   KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[5], true, "layer_5", 6, 200, 2.25f, 0xAA, 0xAB, "layer_5",
		   KNOB_TEXT_ICON_DEFAULT);
	CHECK(pref_eq(&prefs[0], &defaults[0]));
	CHECK(pref_eq(&prefs[1], &defaults[1]));
	CHECK(pref_eq(&prefs[2], &defaults[2]));
	CHECK(pref_eq(&prefs[4], &defaults[4]));
}

static void test_prefs_decode_v2_fallback_truncated_name(void)
{
	static const char names[3][KNOB_PREF_NAME_LEN + 1] = {
		"0123456789ABCDEF",
		"0123456789ABCDEG",
		"0123456789ABCDEH",
	};
	static const char unmatched[KNOB_PREF_NAME_LEN + 1] = "0123456789ABCDEI";
	struct knob_pref prefs[3];
	struct knob_pref defaults[3];
	uint8_t data[3 * KNOB_SETTINGS_PREF_V2_SIZE];

	for (uint8_t i = 0; i < 3; i++) {
		make_default_pref(&prefs[i], names[i], i, 40, 1.0f, 0x04, 0x05, "Lbl",
				  KNOB_TEXT_ICON_DEFAULT);
	}
	memcpy(defaults, prefs, sizeof(defaults));
	memset(data, 0, sizeof(data));

	/* 16-byte name with no trailing NUL matches the truncated default name. */
	build_v2_record(data + 0 * KNOB_SETTINGS_PREF_V2_SIZE, true, names[2], 5, 90, 1.5f,
			0x06, 0x07);
	/* Differs only in the last compared byte: fall back to record index 1. */
	build_v2_record(data + 1 * KNOB_SETTINGS_PREF_V2_SIZE, true, unmatched, 4, 80, 1.75f,
			0x08, 0x09);
	build_v2_record(data + 2 * KNOB_SETTINGS_PREF_V2_SIZE, false, names[1], 3, 70, 2.0f,
			0x0A, 0x0B);

	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, 3, 2, false),
		 KNOB_SETTINGS_PREFS_MIGRATED_V2);

	CHECK_EQ(prefs[2].active, true);
	CHECK(memcmp(prefs[2].name, names[2], KNOB_PREF_NAME_LEN) == 0);
	CHECK_EQ(prefs[2].mode, 5);
	CHECK_EQ(prefs[2].ppr, 90);
	CHECK_NEAR(prefs[2].torque_limit, 1.5f, 1e-6);
	CHECK_EQ(prefs[2].key_up, 0x06);
	CHECK_EQ(prefs[2].key_down, 0x07);
	CHECK_STR_EQ(prefs[2].label, "Lbl");
	CHECK_EQ(prefs[2].icon, KNOB_TEXT_ICON_DEFAULT);

	CHECK_EQ(prefs[1].active, true);
	CHECK(memcmp(prefs[1].name, names[1], KNOB_PREF_NAME_LEN) == 0);
	CHECK_EQ(prefs[1].mode, 4);
	CHECK_EQ(prefs[1].ppr, 80);
	CHECK_NEAR(prefs[1].torque_limit, 1.75f, 1e-6);
	CHECK_EQ(prefs[1].key_up, 0x08);
	CHECK_EQ(prefs[1].key_down, 0x09);
	CHECK_STR_EQ(prefs[1].label, "Lbl");
	CHECK_EQ(prefs[1].icon, KNOB_TEXT_ICON_DEFAULT);

	CHECK(pref_eq(&prefs[0], &defaults[0]));
}

static void test_prefs_decode_v2_invalid_fields(void)
{
	struct knob_pref prefs[TEST_LAYERS];
	uint8_t data[TEST_LAYERS * KNOB_SETTINGS_PREF_V2_SIZE];

	make_default_prefs(prefs);
	memset(data, 0, sizeof(data));

	build_v2_record(data + 2 * KNOB_SETTINGS_PREF_V2_SIZE, true, "layer_2", 8, 0, 3.5f,
			0x01, 0xAA);

	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, TEST_LAYERS,
					    TEST_LEGACY_LAYERS, false),
		 KNOB_SETTINGS_PREFS_MIGRATED_V2);

	/* Defaults: mode 2, ppr 42, key_up 0x06, label "layer_2", icon default. */
	check_pref(&prefs[2], true, "layer_2", 2, 42, 3.5f, 0x06, 0xAA, "layer_2",
		   KNOB_TEXT_ICON_DEFAULT);
}

static void test_prefs_decode_v1_migrate(void)
{
	struct knob_pref prefs[TEST_LAYERS];
	struct knob_pref defaults[TEST_LAYERS];
	uint8_t data[TEST_LEGACY_LAYERS * KNOB_SETTINGS_PREF_V1_SIZE];

	make_default_prefs(prefs);
	memcpy(defaults, prefs, sizeof(defaults));
	memset(data, 0, sizeof(data));

	/* Matches layer_2 by name. */
	build_v1_record(data + 0 * KNOB_SETTINGS_PREF_V1_SIZE, true, "layer_2", 4, 80, 1.5f);
	/* Name not found: falls back to record index 1. */
	build_v1_record(data + 1 * KNOB_SETTINGS_PREF_V1_SIZE, true, "missing_layer", 3, 120,
			2.25f);
	/* Invalid mode/ppr keep defaults, torque still applies. */
	build_v1_record(data + 2 * KNOB_SETTINGS_PREF_V1_SIZE, true, "layer_4", 9, -1, 0.25f);
	/* Inactive: nothing changes for its target. */
	build_v1_record(data + 3 * KNOB_SETTINGS_PREF_V1_SIZE, false, "layer_0", 5, 55, 5.5f);
	/* Matches layer_0 by name. */
	build_v1_record(data + 4 * KNOB_SETTINGS_PREF_V1_SIZE, true, "layer_0", 6, 66, 3.75f);

	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, TEST_LAYERS,
					    TEST_LEGACY_LAYERS, false),
		 KNOB_SETTINGS_PREFS_MIGRATED_V1);

	check_pref(&prefs[0], true, "layer_0", 6, 66, 3.75f, 0, 0, "layer_0",
		   KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[1], true, "layer_1", 3, 120, 2.25f, 0, 0, "layer_1",
		   KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[2], true, "layer_2", 4, 80, 1.5f, 0, 0, "layer_2",
		   KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[3], false, "layer_3", defaults[3].mode, defaults[3].ppr,
		   defaults[3].torque_limit, defaults[3].key_up, defaults[3].key_down,
		   "layer_3", KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[4], true, "layer_4", 4, 44, 0.25f, 0, 0, "layer_4",
		   KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[5], false, "layer_5", defaults[5].mode, defaults[5].ppr,
		   defaults[5].torque_limit, defaults[5].key_up, defaults[5].key_down,
		   "layer_5", KNOB_TEXT_ICON_DEFAULT);
}

static void test_prefs_decode_migration_target_collision(void)
{
	static const char *const names[3] = { "A", "B", "C" };
	struct knob_pref prefs[3];
	uint8_t v1[2 * KNOB_SETTINGS_PREF_V1_SIZE];
	uint8_t v2[3 * KNOB_SETTINGS_PREF_V2_SIZE];

	for (uint8_t i = 0; i < 3; i++) {
		make_default_pref(&prefs[i], names[i], (uint8_t)(1 + i), (int32_t)(40 + i),
				  1.0f + (float)i, (uint32_t)(0x04 + i),
				  (uint32_t)(0x10 + i), names[i], KNOB_TEXT_ICON_DEFAULT);
	}

	/* Two v1 records resolve to C; the last must start from C's default. */
	memset(v1, 0, sizeof(v1));
	build_v1_record(v1 + 0 * KNOB_SETTINGS_PREF_V1_SIZE, true, "C", 4, 20, 2.0f);
	build_v1_record(v1 + 1 * KNOB_SETTINGS_PREF_V1_SIZE, true, "C", 9, -5, 9.0f);
	CHECK_EQ(knob_settings_prefs_decode(v1, sizeof(v1), prefs, 3, 2, false),
		 KNOB_SETTINGS_PREFS_MIGRATED_V1);
	check_pref(&prefs[0], false, "A", 1, 40, 1.0f, 0x04, 0x10, "A", KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[1], false, "B", 2, 41, 2.0f, 0x05, 0x11, "B", KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[2], true, "C", 3, 42, 9.0f, 0, 0, "C", KNOB_TEXT_ICON_DEFAULT);

	/* A matched record and an unmatched fallback can also hit the same layer. */
	for (uint8_t i = 0; i < 3; i++) {
		make_default_pref(&prefs[i], names[i], (uint8_t)(1 + i), (int32_t)(40 + i),
				  1.0f + (float)i, (uint32_t)(0x04 + i),
				  (uint32_t)(0x10 + i), names[i], KNOB_TEXT_ICON_DEFAULT);
	}
	memset(v1, 0, sizeof(v1));
	build_v1_record(v1 + 0 * KNOB_SETTINGS_PREF_V1_SIZE, true, "B", 5, 50, 1.5f);
	build_v1_record(v1 + 1 * KNOB_SETTINGS_PREF_V1_SIZE, true, "missing", 9, 0, 4.5f);
	CHECK_EQ(knob_settings_prefs_decode(v1, sizeof(v1), prefs, 3, 2, false),
		 KNOB_SETTINGS_PREFS_MIGRATED_V1);
	check_pref(&prefs[0], false, "A", 1, 40, 1.0f, 0x04, 0x10, "A", KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[1], true, "B", 2, 41, 4.5f, 0, 0, "B", KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[2], false, "C", 3, 42, 3.0f, 0x06, 0x12, "C", KNOB_TEXT_ICON_DEFAULT);

	/* Same collision rule for v2, with per-field fallback to defaults. */
	for (uint8_t i = 0; i < 3; i++) {
		make_default_pref(&prefs[i], names[i], (uint8_t)(1 + i), (int32_t)(40 + i),
				  1.0f + (float)i, (uint32_t)(0x04 + i),
				  (uint32_t)(0x10 + i), names[i], KNOB_TEXT_ICON_DEFAULT);
	}
	memset(v2, 0, sizeof(v2));
	build_v2_record(v2 + 0 * KNOB_SETTINGS_PREF_V2_SIZE, true, "C", 5, 25, 2.5f, 0x04, 0x05);
	build_v2_record(v2 + 1 * KNOB_SETTINGS_PREF_V2_SIZE, false, "C", 6, 60, 6.0f, 0x07, 0x08);
	build_v2_record(v2 + 2 * KNOB_SETTINGS_PREF_V2_SIZE, true, "C", 8, 0, 4.5f, 0x06, 0x03);
	CHECK_EQ(knob_settings_prefs_decode(v2, sizeof(v2), prefs, 3, 2, false),
		 KNOB_SETTINGS_PREFS_MIGRATED_V2);
	check_pref(&prefs[0], false, "A", 1, 40, 1.0f, 0x04, 0x10, "A", KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[1], false, "B", 2, 41, 2.0f, 0x05, 0x11, "B", KNOB_TEXT_ICON_DEFAULT);
	check_pref(&prefs[2], true, "C", 3, 42, 4.5f, 0x06, 0x12, "C", KNOB_TEXT_ICON_DEFAULT);
}

static void test_prefs_decode_invalid_sizes(void)
{
	struct knob_pref prefs[TEST_LAYERS];
	struct knob_pref defaults[TEST_LAYERS];
	const size_t invalid_sizes[] = { 0,   1,   28,  36,  72,  139, 141,
					 215, 217, 280, 431, 433, 500 };
	uint8_t data[TEST_RAW_MAX];

	make_default_prefs(prefs);
	memcpy(defaults, prefs, sizeof(defaults));
	memset(data, 0, sizeof(data));

	for (size_t i = 0; i < sizeof(invalid_sizes) / sizeof(invalid_sizes[0]); i++) {
		make_default_prefs(prefs);
		CHECK_EQ(knob_settings_prefs_decode(data, invalid_sizes[i], prefs,
						    TEST_LAYERS, TEST_LEGACY_LAYERS, false),
			 KNOB_SETTINGS_PREFS_INVALID_SIZE);
		for (uint8_t j = 0; j < TEST_LAYERS; j++) {
			CHECK(pref_eq(&prefs[j], &defaults[j]));
		}
	}
}

static void test_prefs_decode_invalid_args(void)
{
	struct knob_pref prefs[TEST_LAYERS];
	struct knob_pref defaults[TEST_LAYERS];
	uint8_t data[TEST_LAYERS * KNOB_SETTINGS_PREF_SIZE];

	make_default_prefs(prefs);
	memcpy(defaults, prefs, sizeof(defaults));
	memset(data, 0, sizeof(data));
	build_current_record(data, true, "layer_0", 3, 48, 1.25f, 0x04, 0x05, "Hi", 0xF110);

	CHECK_EQ(knob_settings_prefs_decode(NULL, sizeof(data), prefs, TEST_LAYERS,
					    TEST_LEGACY_LAYERS, false),
		 KNOB_SETTINGS_PREFS_INVALID_SIZE);
	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), NULL, TEST_LAYERS,
					    TEST_LEGACY_LAYERS, false),
		 KNOB_SETTINGS_PREFS_INVALID_SIZE);
	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, 0, 0, false),
		 KNOB_SETTINGS_PREFS_INVALID_SIZE);
	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, TEST_LAYERS,
					    TEST_LAYERS, false),
		 KNOB_SETTINGS_PREFS_INVALID_SIZE);
	CHECK_EQ(knob_settings_prefs_decode(data, sizeof(data), prefs, 5, 6, false),
		 KNOB_SETTINGS_PREFS_INVALID_SIZE);

	for (uint8_t i = 0; i < TEST_LAYERS; i++) {
		CHECK(pref_eq(&prefs[i], &defaults[i]));
	}
}

static void test_keycode_validity(void)
{
	/* Zero clears a binding. */
	CHECK(knob_settings_keycode_valid(0, false));
	CHECK(knob_settings_keycode_valid(0, true));

	/* Keyboard and consumer keycodes work regardless of mouse support. */
	CHECK(knob_settings_keycode_valid(0x04, false));
	CHECK(knob_settings_keycode_valid(0x04, true));
	CHECK(knob_settings_keycode_valid(0xE0, false));
	CHECK(knob_settings_keycode_valid(0xAA, false));
	CHECK(knob_settings_keycode_valid(0xAA, true));

	/* Mouse keycodes require allow_mouse. */
	CHECK(!knob_settings_keycode_valid(0xD1, false));
	CHECK(knob_settings_keycode_valid(0xD1, true));
	CHECK(!knob_settings_keycode_valid(0xF0, false));
	CHECK(knob_settings_keycode_valid(0xF0, true));

	/* Unsupported mouse codes and out-of-range codes are always invalid. */
	CHECK(!knob_settings_keycode_valid(0xDB, false));
	CHECK(!knob_settings_keycode_valid(0xDB, true));
	CHECK(!knob_settings_keycode_valid(0x01, false));
	CHECK(!knob_settings_keycode_valid(0x01, true));
	CHECK(!knob_settings_keycode_valid(0x2000, false));
	CHECK(!knob_settings_keycode_valid(0x2000, true));
}

static void test_pref_update_activation(void)
{
	struct knob_pref pref = make_update_pref(false, 1);
	struct knob_pref before = pref;
	struct knob_pref_update update = make_update();

	/* Absent fields are ignored even when their stored values are garbage. */
	update.mode = 99;
	update.ppr = 0;
	update.torque_limit = 9.0f;
	update.label = NULL;
	update.icon = 0;
	update.key_up = 0x01;
	update.key_down = 0x01;

	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.active, true);
	CHECK_EQ(pref.mode, before.mode);
	CHECK_EQ(pref.ppr, before.ppr);
	CHECK_NEAR(pref.torque_limit, before.torque_limit, 1e-6);
	CHECK_STR_EQ(pref.label, before.label);
	CHECK_EQ(pref.icon, before.icon);
	CHECK_EQ(pref.key_up, before.key_up);
	CHECK_EQ(pref.key_down, before.key_down);

	pref = make_update_pref(true, 2);
	update = make_update();
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.active, true);
}

static void test_pref_update_mode(void)
{
	struct knob_pref pref = make_update_pref(true, 3);
	struct knob_pref before;
	struct knob_pref_update update = make_update();

	/* Active pref switching to the same mode keeps its torque limit. */
	update.has_mode = true;
	update.mode = 3;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.mode, 3);
	CHECK_NEAR(pref.torque_limit, 1.0f, 1e-6);

	/* Inactive pref needs the default torque lookup even for the same mode. */
	pref = make_update_pref(false, 3);
	update = make_update();
	update.has_mode = true;
	update.mode = 3;
	CHECK(knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					false));
	CHECK_EQ(pref.mode, 3);
	CHECK_NEAR(pref.torque_limit, 0.4f, 1e-6);
	CHECK_EQ(pref.active, true);

	/* Changed mode picks the torque default for the new mode. */
	pref = make_update_pref(true, 3);
	update = make_update();
	update.has_mode = true;
	update.mode = 5;
	CHECK(knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					false));
	CHECK_EQ(pref.mode, 5);
	CHECK_NEAR(pref.torque_limit, 0.6f, 1e-6);

	/* Maximum mode is accepted. */
	pref = make_update_pref(true, 0);
	update = make_update();
	update.has_mode = true;
	update.mode = KNOB_SETTINGS_MODE_MAX;
	CHECK(knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					false));
	CHECK_EQ(pref.mode, KNOB_SETTINGS_MODE_MAX);
	CHECK_NEAR(pref.torque_limit, 0.8f, 1e-6);

	/* Mode 0 never performs a torque lookup. */
	pref = make_update_pref(true, 3);
	update = make_update();
	update.has_mode = true;
	update.mode = 0;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.mode, 0);
	CHECK_NEAR(pref.torque_limit, 1.0f, 1e-6);

	pref = make_update_pref(false, 3);
	update = make_update();
	update.has_mode = true;
	update.mode = 0;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.mode, 0);
	CHECK_NEAR(pref.torque_limit, 1.0f, 1e-6);
	CHECK_EQ(pref.active, true);

	/* Out-of-range modes are rejected atomically. */
	pref = make_update_pref(true, 3);
	before = pref;
	update = make_update();
	update.has_mode = true;
	update.mode = KNOB_SETTINGS_MODE_MAX + 1U;
	CHECK(!knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					 false));
	CHECK(pref_eq(&pref, &before));

	update.mode = UINT32_MAX;
	CHECK(!knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					 false));
	CHECK(pref_eq(&pref, &before));

	/* Missing or too-small torque tables are rejected when lookup is needed. */
	update = make_update();
	update.has_mode = true;
	update.mode = 5;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, TEST_TORQUE_COUNT, false));
	CHECK(pref_eq(&pref, &before));
	CHECK(!knob_settings_pref_update(&pref, &update, default_torques, 5, false));
	CHECK(pref_eq(&pref, &before));
	CHECK(!knob_settings_pref_update(&pref, &update, default_torques, 4, false));
	CHECK(pref_eq(&pref, &before));

	update.mode = 4;
	CHECK(!knob_settings_pref_update(&pref, &update, default_torques, 4, false));
	CHECK(pref_eq(&pref, &before));
	update.mode = 2;
	CHECK(knob_settings_pref_update(&pref, &update, default_torques, 4, false));
	CHECK_EQ(pref.mode, 2);
	CHECK_NEAR(pref.torque_limit, 0.3f, 1e-6);

	/* Inactive pref switching to mode 5 also needs the lookup. */
	pref = make_update_pref(false, 5);
	before = pref;
	update = make_update();
	update.has_mode = true;
	update.mode = 5;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, TEST_TORQUE_COUNT, false));
	CHECK(pref_eq(&pref, &before));
}

static void test_pref_update_ppr(void)
{
	struct knob_pref pref = make_update_pref(true, 3);
	struct knob_pref before = pref;
	struct knob_pref_update update = make_update();

	update.has_ppr = true;
	update.ppr = 0;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	update.ppr = (uint32_t)INT32_MAX + 1U;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	update.ppr = UINT32_MAX;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	update.ppr = 1;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.ppr, 1);

	pref = make_update_pref(true, 3);
	update = make_update();
	update.has_ppr = true;
	update.ppr = (uint32_t)INT32_MAX;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.ppr, INT32_MAX);
}

static void test_pref_update_torque(void)
{
	struct knob_pref pref = make_update_pref(true, 3);
	struct knob_pref_update update = make_update();

	update.has_torque_limit = true;
	update.torque_limit = 2.25f;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_NEAR(pref.torque_limit, 2.25f, 1e-6);
	CHECK_EQ(pref.mode, 3);

	/* Explicit torque overrides the mode default lookup. */
	pref = make_update_pref(true, 3);
	update = make_update();
	update.has_mode = true;
	update.mode = 5;
	update.has_torque_limit = true;
	update.torque_limit = 9.5f;
	CHECK(knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					false));
	CHECK_EQ(pref.mode, 5);
	CHECK_NEAR(pref.torque_limit, 9.5f, 1e-6);

	/* Torque applies even while activating an inactive pref. */
	pref = make_update_pref(false, 4);
	update = make_update();
	update.has_torque_limit = true;
	update.torque_limit = 0.75f;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.active, true);
	CHECK_NEAR(pref.torque_limit, 0.75f, 1e-6);
	CHECK_EQ(pref.mode, 4);

	/* Torque is stored as given, including negative values. */
	update = make_update();
	update.has_torque_limit = true;
	update.torque_limit = -1.5f;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_NEAR(pref.torque_limit, -1.5f, 1e-6);
}

static void test_pref_update_label(void)
{
	const char long_label[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
	const char bad_utf8[] = { (char)0xFF, '\0' };
	char too_long[KNOB_PREF_LABEL_LEN + 1];
	struct knob_pref pref = make_update_pref(true, 3);
	struct knob_pref before;
	struct knob_pref_update update = make_update();

	memcpy(pref.label, long_label, sizeof(long_label) - 1);
	before = pref;

	/* A short valid label clears the trailing bytes of the old label. */
	update = make_update();
	update.has_label = true;
	update.label = "Hi";
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_STR_EQ(pref.label, "Hi");
	for (size_t i = 2; i < KNOB_PREF_LABEL_LEN; i++) {
		CHECK_EQ(pref.label[i], 0);
	}
	before = pref;

	update = make_update();
	update.has_label = true;

	update.label = "";
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	memset(too_long, 'a', KNOB_PREF_LABEL_LEN);
	too_long[KNOB_PREF_LABEL_LEN] = '\0';
	update.label = too_long;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	update.label = bad_utf8;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	update.label = NULL;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	update.label = "New Label";
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_STR_EQ(pref.label, "New Label");
}

static void test_pref_update_icon(void)
{
	struct knob_pref pref = make_update_pref(true, 3);
	struct knob_pref before = pref;
	struct knob_pref_update update = make_update();

	update.has_icon = true;
	update.icon = KNOB_TEXT_ICON_MIN;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.icon, KNOB_TEXT_ICON_MIN);

	update.icon = KNOB_TEXT_ICON_MAX;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.icon, KNOB_TEXT_ICON_MAX);

	before = pref;
	update.icon = 0;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	update.icon = KNOB_TEXT_ICON_MIN - 1U;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	update.icon = KNOB_TEXT_ICON_MAX + 1U;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	update.icon = UINT32_MAX;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));
}

static void test_pref_update_keys(void)
{
	struct knob_pref pref = make_update_pref(true, 3);
	struct knob_pref before;
	struct knob_pref_update update = make_update();

	/* Consumer keycode applies to key_up only. */
	update.has_key_up = true;
	update.key_up = 0xAA;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.key_up, 0xAA);
	CHECK_EQ(pref.key_down, 0x05);

	/* Modifier keycode applies to key_down only. */
	update = make_update();
	update.has_key_down = true;
	update.key_down = 0xE0;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.key_up, 0xAA);
	CHECK_EQ(pref.key_down, 0xE0);

	/* Zero is valid and clears the binding. */
	update = make_update();
	update.has_key_up = true;
	update.key_up = 0;
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK_EQ(pref.key_up, 0);

	before = pref;
	update = make_update();
	update.has_key_up = true;
	update.key_up = 0x01;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	update.key_up = 0x2000;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));

	/* Mouse keycodes depend on the allow_mouse flag. */
	update.key_up = 0xD1;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, true));
	CHECK_EQ(pref.key_up, 0xD1);

	update = make_update();
	update.has_key_up = true;
	update.key_up = 0xDB;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, true));

	update = make_update();
	update.has_key_down = true;
	update.key_down = 0xD2;
	before = pref;
	CHECK(!knob_settings_pref_update(&pref, &update, NULL, 0, false));
	CHECK(pref_eq(&pref, &before));
	CHECK(knob_settings_pref_update(&pref, &update, NULL, 0, true));
	CHECK_EQ(pref.key_down, 0xD2);
}

static void test_pref_update_atomicity(void)
{
	struct knob_pref pref = make_update_pref(true, 3);
	struct knob_pref before = pref;
	struct knob_pref_update update = make_update();

	/* One invalid field leaves the whole pref untouched. */
	update.has_mode = true;
	update.mode = 5;
	update.has_ppr = true;
	update.ppr = 96;
	update.has_torque_limit = true;
	update.torque_limit = 4.0f;
	update.has_label = true;
	update.label = "Combo";
	update.has_icon = true;
	update.icon = 0xF1A0;
	update.has_key_up = true;
	update.key_up = 0x04;
	update.has_key_down = true;
	update.key_down = 0x01;
	CHECK(!knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					 false));
	CHECK(pref_eq(&pref, &before));

	/* Fixing the invalid field commits every change. */
	update.key_down = 0xAA;
	CHECK(knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					false));
	check_pref(&pref, true, "layer_0", 5, 96, 4.0f, 0x04, 0xAA, "Combo", 0xF1A0);

	/* Invalid mode rejected even when every other field is valid. */
	pref = make_update_pref(false, 2);
	before = pref;
	update = make_update();
	update.has_mode = true;
	update.mode = KNOB_SETTINGS_MODE_MAX + 1U;
	update.has_ppr = true;
	update.ppr = 96;
	update.has_label = true;
	update.label = "Combo";
	CHECK(!knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					 false));
	CHECK(pref_eq(&pref, &before));

	/* Invalid icon rejected after a valid mode change. */
	pref = make_update_pref(false, 2);
	before = pref;
	update = make_update();
	update.has_mode = true;
	update.mode = 5;
	update.has_icon = true;
	update.icon = 0;
	CHECK(!knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					 false));
	CHECK(pref_eq(&pref, &before));
}

static void test_pref_update_preserve_active(void)
{
	struct knob_pref pref = make_update_pref(false, 1);
	struct knob_pref_update update = make_update();

	/* Patching an inactive pref keeps it inactive. */
	update.has_label = true;
	update.label = "Renamed";
	update.has_icon = true;
	update.icon = 0xF1A0;
	update.has_key_up = true;
	update.key_up = 0x04;
	update.has_key_down = true;
	update.key_down = 0x05;
	update.preserve_active = true;
	CHECK(knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					false));
	check_pref(&pref, false, "layer_0", 1, 48, 1.0f, 0x04, 0x05, "Renamed", 0xF1A0);

	/* Patching an active pref keeps it active. */
	pref = make_update_pref(true, 2);
	update = make_update();
	update.has_mode = true;
	update.mode = 3;
	update.preserve_active = true;
	CHECK(knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					false));
	CHECK_EQ(pref.active, true);
	CHECK_EQ(pref.mode, 3);

	/* An invalid field still rejects the whole update. */
	pref = make_update_pref(false, 1);
	struct knob_pref before = pref;
	update = make_update();
	update.has_ppr = true;
	update.ppr = 64;
	update.has_mode = true;
	update.mode = KNOB_SETTINGS_MODE_MAX + 1U;
	update.preserve_active = true;
	CHECK(!knob_settings_pref_update(&pref, &update, default_torques, TEST_TORQUE_COUNT,
					 false));
	CHECK(pref_eq(&pref, &before));
}

static void test_pref_update_null_args(void)
{
	struct knob_pref pref = make_update_pref(true, 3);
	struct knob_pref_update update = make_update();

	CHECK(!knob_settings_pref_update(NULL, &update, default_torques, TEST_TORQUE_COUNT, false));
	CHECK(!knob_settings_pref_update(&pref, NULL, default_torques, TEST_TORQUE_COUNT, false));
	CHECK(!knob_settings_pref_update(NULL, NULL, NULL, 0, false));
	CHECK_EQ(pref.active, true);
	CHECK_EQ(pref.mode, 3);
	CHECK_EQ(pref.ppr, 48);
	CHECK_NEAR(pref.torque_limit, 1.0f, 1e-6);
}

int main(void)
{
	test_constants_and_layout();
	test_layout_decode_current();
	test_layout_decode_v2_migrate();
	test_layout_decode_v1_migrate();
	test_layout_decode_smaller_layer_counts();
	test_layout_decode_invalid_size();
	test_layout_decode_invalid_data();
	test_layout_decode_invalid_args();
	test_prefs_decode_current();
	test_prefs_decode_current_invalid_fields();
	test_prefs_decode_current_mouse_flag();
	test_prefs_decode_v2_name_match();
	test_prefs_decode_v2_fallback_truncated_name();
	test_prefs_decode_v2_invalid_fields();
	test_prefs_decode_v1_migrate();
	test_prefs_decode_migration_target_collision();
	test_prefs_decode_invalid_sizes();
	test_prefs_decode_invalid_args();
	test_keycode_validity();
	test_pref_update_activation();
	test_pref_update_mode();
	test_pref_update_ppr();
	test_pref_update_torque();
	test_pref_update_label();
	test_pref_update_icon();
	test_pref_update_keys();
	test_pref_update_atomicity();
	test_pref_update_preserve_active();
	test_pref_update_null_args();

	TEST_RETURN();
}
