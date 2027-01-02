/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include <arm_math.h>
#include <stdint.h>
#include <string.h>

#include "handler.h"
#include "usb_comm.pb.h"

#include <zephyr/device.h>
#include <knob/drivers/knob.h>
#include <knob/drivers/motor.h>

#include <zmk/keymap.h>
#include <app/knob_settings.h>
#include <knob_app.h>

#include <pb_encode.h>

#define KNOB_NODE DT_ALIAS(knob)
#define MOTOR_NODE DT_PHANDLE(KNOB_NODE, motor)

#define DEG(deg) (deg / 360.0f * (PI * 2.0f))

#define PROFILE_TORQUE_LIMIT(node) (float)DT_PROP_OR(node, torque_limit_mv, 0) / 1000.0f,

static const struct device *knob = DEVICE_DT_GET(KNOB_NODE);
static const struct device *motor = DEVICE_DT_GET(MOTOR_NODE);

static const float default_torque_limits[] = { DT_FOREACH_CHILD(KNOB_NODE, PROFILE_TORQUE_LIMIT) };

static struct motor_state state = {};

static bool handle_motor_get_state(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				   const void *bytes, uint32_t bytes_len)
{
	usb_comm_MotorState *res = &d2h->payload.motor_state;

	if (!motor) {
		return false;
	}

	motor_inspect(motor, &state);

	res->timestamp = state.timestamp;
	res->control_mode = (usb_comm_MotorState_ControlMode)state.control_mode;
	res->current_angle = state.current_angle;
	res->current_velocity = state.current_velocity;
	res->target_angle = state.target_angle;
	res->target_velocity = state.target_velocity;
	res->target_voltage = state.target_voltage;

	return true;
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_MOTOR_GET_STATE, usb_comm_MessageD2H_motor_state_tag,
			handle_motor_get_state);

static bool write_prefs(pb_ostream_t *stream, const pb_field_t *field, void *const *arg)
{
	const struct knob_pref *prefs;
	const uint8_t *order = knob_app_get_layer_order();
	int layers = knob_app_get_prefs(&prefs, NULL);
	if (!layers) {
		return false;
	}

	for (int pos = 0; pos < layers; pos++) {
		uint8_t i = order != NULL ? order[pos] : pos;
		if (i >= layers) {
			return false;
		}

		if (!pb_encode_tag_for_field(stream, field)) {
			return false;
		}

		usb_comm_KnobConfig_Pref pref = usb_comm_KnobConfig_Pref_init_zero;
		enum knob_function_kind kind = knob_app_get_function_kind(i);

		pref.layer_id = i;
		strncpy(pref.layer_name, prefs[i].label, sizeof(pref.layer_name) - 1);
		pref.layer_name[sizeof(pref.layer_name) - 1] = '\0';
		pref.has_layer_name = true;
		pref.icon = prefs[i].icon;
		pref.has_icon = true;
		pref.active = prefs[i].active;
		pref.mode = (usb_comm_KnobConfig_Mode)prefs[i].mode;
		pref.has_mode = true;
		pref.ppr = prefs[i].ppr;
		pref.has_ppr = true;
		pref.torque_limit = prefs[i].torque_limit;
		pref.has_torque_limit = true;
		pref.disabled = knob_app_is_layer_disabled(i);
		pref.has_disabled = true;
		pref.kind = (usb_comm_KnobConfig_Pref_Kind)kind;
		pref.has_kind = true;
		if (kind == KNOB_FUNCTION_KEYBIND) {
			pref.key_up = prefs[i].key_up;
			pref.has_key_up = true;
			pref.key_down = prefs[i].key_down;
			pref.has_key_down = true;
		}

		if (!pb_encode_submessage(stream, usb_comm_KnobConfig_Pref_fields, &pref)) {
			return false;
		}
	}

	return true;
}

static bool fill_knob_config(usb_comm_KnobConfig *res)
{
	if (!knob) {
		return false;
	}

	res->demo = knob_app_get_demo();
	res->mode = (usb_comm_KnobConfig_Mode)knob_get_mode(knob);
	res->prefs.funcs.encode = write_prefs;
	res->active_layer = zmk_keymap_highest_layer_active();
	res->has_active_layer = true;

	return true;
}

static bool handle_knob_get_config(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				   const void *bytes, uint32_t bytes_len)
{
	return fill_knob_config(&d2h->payload.knob_config);
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_KNOB_GET_CONFIG, usb_comm_MessageD2H_knob_config_tag,
			handle_knob_get_config);

static bool handle_knob_set_config(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				   const void *bytes, uint32_t bytes_len)
{
	const usb_comm_KnobConfig *req = &h2d->payload.knob_config;

	if (!knob) {
		return false;
	}

	if (req->demo) {
		knob_app_set_demo(true);
		knob_set_mode(knob, (enum knob_mode)req->mode);
		if (req->mode == usb_comm_KnobConfig_Mode_DAMPED) {
			knob_set_position_limit(knob, DEG(110.0f), DEG(250.0f));
		} else {
			knob_set_position_limit(knob, 0.0f, 0.0f);
		}
	} else {
		knob_set_position_limit(knob, 0.0f, 0.0f);
		knob_app_set_demo(false);
	}

	return handle_knob_get_config(h2d, d2h, NULL, 0);
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_KNOB_SET_CONFIG, usb_comm_MessageD2H_knob_config_tag,
			handle_knob_set_config);

static bool handle_knob_set_layout(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				   const void *bytes, uint32_t bytes_len)
{
	const usb_comm_KnobLayout *req = &h2d->payload.knob_layout;
	uint8_t order[8];
	uint8_t disabled[8];

	if (req->order_count != knob_app_layer_count() ||
	    req->order_count > ARRAY_SIZE(order) || req->disabled_count > ARRAY_SIZE(disabled)) {
		return false;
	}

	for (uint8_t i = 0; i < req->order_count; i++) {
		if (req->order[i] > UINT8_MAX) {
			return false;
		}
		order[i] = req->order[i];
	}

	for (uint8_t i = 0; i < req->disabled_count; i++) {
		if (req->disabled[i] > UINT8_MAX) {
			return false;
		}
		disabled[i] = req->disabled[i];
	}

	if (knob_app_set_layout(order, req->order_count, disabled, req->disabled_count) != 0) {
		return false;
	}

	return fill_knob_config(&d2h->payload.knob_layout_result);
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_KNOB_SET_LAYOUT, usb_comm_MessageD2H_knob_layout_result_tag,
			handle_knob_set_layout);

static bool pref_has_patch(const usb_comm_KnobConfig_Pref *req)
{
	return req->has_mode || req->has_ppr || req->has_torque_limit || req->has_layer_name ||
	       req->has_icon || req->has_key_up || req->has_key_down;
}

static bool handle_knob_update_pref(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				    const void *bytes, uint32_t bytes_len)
{
	const usb_comm_KnobConfig_Pref *req = &h2d->payload.knob_pref;
	usb_comm_KnobConfig_Pref *res = &d2h->payload.knob_pref;
	const struct knob_pref *pref;

	if (req->layer_id >= knob_app_layer_count()) {
		return false;
	}

	/*
	 * active=false without any patch field keeps resetting the pref; with
	 * patch fields it patches the pref without marking it customized.
	 */
	if (req->active || pref_has_patch(req)) {
		pref = knob_app_get_pref(req->layer_id);
		if (pref == NULL) {
			return false;
		}

		struct knob_pref next = *pref;
		struct knob_pref_update update = {
			.has_mode = req->has_mode,
			.mode = (uint32_t)req->mode,
			.has_ppr = req->has_ppr,
			.ppr = req->ppr,
			.has_torque_limit = req->has_torque_limit,
			.torque_limit = req->torque_limit,
			.has_label = req->has_layer_name,
			.label = req->layer_name,
			.has_icon = req->has_icon,
			.icon = req->icon,
			.has_key_up = req->has_key_up,
			.key_up = req->key_up,
			.has_key_down = req->has_key_down,
			.key_down = req->key_down,
			.preserve_active = !req->active,
		};

		if (!knob_settings_pref_update(&next, &update, default_torque_limits,
					       (uint8_t)ARRAY_SIZE(default_torque_limits),
					       knob_app_mouse_enabled())) {
			return false;
		}

		knob_app_set_pref(req->layer_id, &next);
	} else {
		knob_app_reset_pref(req->layer_id);
	}

	pref = knob_app_get_pref(req->layer_id);
	if (pref == NULL) {
		return false;
	}

	res->layer_id = req->layer_id;
	strncpy(res->layer_name, pref->label, sizeof(res->layer_name) - 1);
	res->layer_name[sizeof(res->layer_name) - 1] = '\0';
	res->has_layer_name = true;
	res->icon = pref->icon;
	res->has_icon = true;
	res->active = pref->active;
	res->mode = (usb_comm_KnobConfig_Mode)pref->mode;
	res->has_mode = true;
	res->ppr = pref->ppr;
	res->has_ppr = true;
	res->torque_limit = pref->torque_limit;
	res->has_torque_limit = true;
	res->disabled = knob_app_is_layer_disabled(req->layer_id);
	res->has_disabled = true;

	enum knob_function_kind kind = knob_app_get_function_kind(req->layer_id);
	res->kind = (usb_comm_KnobConfig_Pref_Kind)kind;
	res->has_kind = true;
	if (kind == KNOB_FUNCTION_KEYBIND) {
		res->key_up = pref->key_up;
		res->has_key_up = true;
		res->key_down = pref->key_down;
		res->has_key_down = true;
	}

	return true;
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_KNOB_UPDATE_PREF, usb_comm_MessageD2H_knob_pref_tag,
			handle_knob_update_pref);
