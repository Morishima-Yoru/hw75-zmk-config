/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#include "handler.h"
#include "usb_comm.pb.h"

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <eink_app.h>

#include <pb_encode.h>
#include <pb_decode.h>

#define EINK_NODE DT_ALIAS(eink)
#define EINK_WIDTH DT_PROP(EINK_NODE, width)
#define EINK_HEIGHT DT_PROP(EINK_NODE, height)
#define EINK_BITS_LEN ((size_t)(EINK_WIDTH) / 8U * (size_t)(EINK_HEIGHT))

static bool handle_eink_set_image(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				  const void *bytes, uint32_t bytes_len)
{
	const usb_comm_EinkImage *req = &h2d->payload.eink_image;
	usb_comm_EinkImage *res = &d2h->payload.eink_image;

	if (req->has_threshold && req->threshold > UINT16_MAX) {
		return false;
	}

	struct eink_state_info info = {
		.id = req->id,
		.threshold = req->has_threshold ? req->threshold : EINK_STATE_DEFAULT_THRESHOLD,
		.invert = req->has_invert && req->invert,
		.dither = req->has_dither && req->dither,
	};

	res->id = req->id;

	bool partial = req->has_partial && req->partial;
	int ret;

	if (req->has_x && req->has_y && req->has_width && req->has_height) {
		ret = eink_update_region(bytes, bytes_len, req->x, req->y, req->width, req->height,
					 partial, &info);
	} else {
		ret = eink_update(bytes, bytes_len, partial, &info);
	}

	return ret == 0;
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_EINK_SET_IMAGE, usb_comm_MessageD2H_eink_image_tag,
			handle_eink_set_image);

static bool write_eink_bits(pb_ostream_t *stream, const pb_field_t *field, void *const *arg)
{
	const uint8_t *bits = *arg;

	if (!pb_encode_tag_for_field(stream, field)) {
		return false;
	}
	return pb_encode_string(stream, bits, EINK_BITS_LEN);
}

static bool handle_eink_get_state(const usb_comm_MessageH2D *h2d, usb_comm_MessageD2H *d2h,
				  const void *bytes, uint32_t bytes_len)
{
	usb_comm_EinkState *res = &d2h->payload.eink_state;
	const struct eink_state_model *state = eink_app_get_state();
	const struct eink_state_info *info = eink_state_model_info(state);

	res->present = info != NULL;
	if (info == NULL) {
		return true;
	}

	res->id = info->id;
	res->has_id = true;
	res->threshold = info->threshold;
	res->has_threshold = true;
	res->invert = info->invert;
	res->has_invert = true;
	res->dither = info->dither;
	res->has_dither = true;
	res->width = EINK_WIDTH;
	res->has_width = true;
	res->height = EINK_HEIGHT;
	res->has_height = true;
	res->bits.funcs.encode = write_eink_bits;
	res->bits.arg = (void *)eink_state_model_bits(state);

	return true;
}

USB_COMM_HANDLER_DEFINE(usb_comm_Action_EINK_GET_STATE, usb_comm_MessageD2H_eink_state_tag,
			handle_eink_get_state);
