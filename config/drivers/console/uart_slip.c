/*
 * Copyright (c) 2022-2023 XiNGRZ
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_uart_slip

#include <zephyr/device.h>
#include <zephyr/kernel.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(uart_slip, CONFIG_UART_SLIP_LOG_LEVEL);

#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/console/uart_slip.h>

#include <zephyr/sys/ring_buffer.h>

#include <app/slip_frame.h>

struct uart_slip_data {
	uint8_t rx_buf[CONFIG_UART_SLIP_RX_RING_BUFFER_SIZE];
	struct ring_buf rx_rb;

	struct slip_frame_decoder decoder;
};

struct uart_slip_config {
	const struct device *uart;
};

int uart_slip_send(const struct device *dev, const uint8_t *buf, uint32_t len)
{
	const struct uart_slip_config *config = dev->config;

	uint8_t b;
	uint8_t encoded[2];

	LOG_HEXDUMP_DBG(buf, len, "TX");

	uart_poll_out(config->uart, SLIP_FRAME_END);
	while (len--) {
		uint32_t count;

		b = *buf++;
		count = slip_frame_encode_byte(b, encoded);
		for (uint32_t i = 0; i < count; i++) {
			uart_poll_out(config->uart, encoded[i]);
		}
	}
	uart_poll_out(config->uart, SLIP_FRAME_END);

	return 0;
}

int uart_slip_receive(const struct device *dev, uint8_t *buf, uint32_t limit, uint32_t *len)
{
	struct uart_slip_data *data = dev->data;

	uint8_t b;

	*len = 0;
	while (*len <= limit) {
		uint8_t out = 0;

		if (!ring_buf_get(&data->rx_rb, &b, 1)) {
			k_usleep(10);
			continue;
		}

		switch (slip_frame_decode(&data->decoder, b, *len, &out)) {
		case SLIP_FRAME_DECODE_BYTE:
			*(buf + *len) = out;
			*len += 1;
			break;
		case SLIP_FRAME_DECODE_COMPLETE:
			LOG_HEXDUMP_DBG(buf, *len, "RX");
			return 0;
		case SLIP_FRAME_DECODE_NONE:
		case SLIP_FRAME_DECODE_IGNORED:
			break;
		}

		k_yield();
	}

	return -ENOMEM;
}

static void uart_slip_isr(const struct device *uart, void *user_data)
{
	const struct device *dev = (const struct device *)user_data;
	struct uart_slip_data *data = dev->data;

	int ret;
	uint8_t *buf;
	uint32_t bytes_allocated = 0;
	uint32_t bytes_read = 0;

	while (uart_irq_update(uart) && uart_irq_rx_ready(uart)) {
		if (!bytes_allocated) {
			bytes_allocated = ring_buf_put_claim(&data->rx_rb, &buf, UINT32_MAX);
		}
		if (!bytes_allocated) {
			LOG_ERR("Ring buffer full");
			break;
		}

		ret = uart_fifo_read(uart, buf, bytes_allocated);
		if (ret <= 0) {
			continue;
		}

		buf += ret;
		bytes_read += ret;
		bytes_allocated -= ret;
	}

	ring_buf_put_finish(&data->rx_rb, bytes_read);
}

int uart_slip_init(const struct device *dev)
{
	struct uart_slip_data *data = dev->data;
	const struct uart_slip_config *config = dev->config;

	if (!device_is_ready(config->uart)) {
		LOG_ERR("%s: UART device is not ready: %s", dev->name, config->uart->name);
		return -ENODEV;
	}

	ring_buf_init(&data->rx_rb, sizeof(data->rx_buf), data->rx_buf);

	uart_irq_rx_disable(config->uart);
	uart_irq_tx_disable(config->uart);

	/* Drain the fifo */
	uint8_t c;
	while (uart_fifo_read(config->uart, &c, 1)) {
		continue;
	}

	uart_irq_callback_user_data_set(config->uart, uart_slip_isr, (void *)dev);
	uart_irq_rx_enable(config->uart);

	return 0;
}

#define UART_SLIP_INST(n)                                                                          \
	static struct uart_slip_data uart_slip_data_##n = {                                        \
		.decoder = SLIP_FRAME_DECODER_INIT,                                                \
	};                                                                                         \
                                                                                                   \
	static const struct uart_slip_config uart_slip_config_##n = {                              \
		.uart = DEVICE_DT_GET(DT_INST_PHANDLE(n, uart)),                                   \
	};                                                                                         \
                                                                                                   \
	DEVICE_DT_INST_DEFINE(n, uart_slip_init, NULL, &uart_slip_data_##n, &uart_slip_config_##n, \
			      POST_KERNEL, CONFIG_UART_SLIP_INIT_PRIORITY, NULL);

DT_INST_FOREACH_STATUS_OKAY(UART_SLIP_INST)
