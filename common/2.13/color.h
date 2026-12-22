/*
 * Author: Jason Yang <jason98166@gmail.com>
 * Date: 2026-12-22
 *
 * 2.13" 4-color PixPaper: refresh in the background, driven by polling.
 */

#ifndef PIXPAPER_213_C_H
#define PIXPAPER_213_C_H

#include "../epd_spi.h"

#define PP213C_IMAGE_BYTES (250 * 32)
#define PP213C_SETTLE_MS 2
#define PP213C_BUSY_REACTION_MS 1000
#define PP213C_COMMAND_TIMEOUT_MS 5000
#define PP213C_REFRESH_TIMEOUT_MS 60000

enum {
	PP213C_POWER_ON = 0x04,
	PP213C_DATA_START_TRANSMISSION = 0x10,
	PP213C_DISPLAY_REFRESH = 0x12,
};

enum pp213c_state {
	PP213C_IDLE,
	PP213C_POWERING_ON,
	PP213C_WAITING_FOR_BUSY,
	PP213C_REFRESHING,
};

struct pp213c {
	struct epd_spi epd;
	enum pp213c_state state;
	uint64_t started_ms, state_since_ms, finished_ms;
};

#define PP213C_DEFAULTS {						\
	.epd = { .name = "color", .speed_hz = 5000000,			\
		 .busy_level = 0 },					\
}

static const struct {
	uint8_t reg, len, values[7];
} pp213c_init_sequence[] = {
	{ 0x4D, 1, { 0x78 } },
	{ 0x00, 2, { 0x0F, 0x09 } },
	{ 0x01, 6, { 0x07, 0x00, 0x22, 0x78, 0x0A, 0x22 } },
	{ 0x03, 3, { 0x10, 0x54, 0x44 } },
	{ 0x06, 7, { 0x0F, 0x0A, 0x2F, 0x25, 0x22, 0x2E, 0x21 } },
	{ 0x30, 1, { 0x02 } },
	{ 0x41, 1, { 0x00 } },
	{ 0x50, 1, { 0x37 } },
	{ 0x60, 2, { 0x02, 0x02 } },
	{ 0x61, 4, { 0x00, 0x80, 0x00, 0xFA } },
	{ 0x65, 4, { 0x00, 0x00, 0x00, 0x00 } },
	{ 0xE7, 1, { 0x1C } },
	{ 0xE3, 1, { 0x22 } },
	{ 0xE0, 1, { 0x00 } },
	{ 0xB4, 1, { 0xD0 } },
	{ 0xB5, 1, { 0x03 } },
	{ 0xE9, 1, { 0x01 } },
};

static inline void pp213c_wait(struct pp213c *panel)
{
	epd_wait_until_idle(&panel->epd, PP213C_COMMAND_TIMEOUT_MS);
}

static inline void pp213c_load(struct pp213c *panel, const uint8_t *image)
{
	struct epd_spi *epd = &panel->epd;

	epd_sleep_ms(50);
	epd_hw_reset(epd, 50);
	epd_sleep_ms(1000);
	pp213c_wait(panel);

	for (size_t i = 0; i < sizeof(pp213c_init_sequence) /
			       sizeof(pp213c_init_sequence[0]); i++) {
		epd_write_command(epd, pp213c_init_sequence[i].reg);
		epd_write_data(epd, pp213c_init_sequence[i].values,
			       pp213c_init_sequence[i].len);
		pp213c_wait(panel);
	}

	epd_write_command(epd, PP213C_DATA_START_TRANSMISSION);
	epd_sleep_ms(10);
	epd_write_data(epd, image, PP213C_IMAGE_BYTES);
	pp213c_wait(panel);
}

static inline void pp213c_enter(struct pp213c *panel, enum pp213c_state state)
{
	panel->state = state;
	panel->state_since_ms = epd_now_ms();
}

static inline void pp213c_execute(struct pp213c *panel, uint8_t command)
{
	const uint8_t zero = 0;

	epd_write_command(&panel->epd, command);
	epd_sleep_ms(10);
	epd_write_data(&panel->epd, &zero, 1);
}

static inline void pp213c_start_refresh(struct pp213c *panel)
{
	panel->started_ms = epd_now_ms();
	pp213c_execute(panel, PP213C_POWER_ON);
	pp213c_enter(panel, PP213C_POWERING_ON);
}

static inline void pp213c_poll(struct pp213c *panel)
{
	uint64_t elapsed = epd_now_ms() - panel->state_since_ms;

	switch (panel->state) {
	case PP213C_IDLE:
		break;
	case PP213C_POWERING_ON:
		if (elapsed > PP213C_COMMAND_TIMEOUT_MS)
			epd_die(&panel->epd, "power on never finished");
		if (elapsed < PP213C_SETTLE_MS || epd_is_busy(&panel->epd))
			break;
		pp213c_execute(panel, PP213C_DISPLAY_REFRESH);
		pp213c_enter(panel, PP213C_WAITING_FOR_BUSY);
		break;
	case PP213C_WAITING_FOR_BUSY:
		if (elapsed > PP213C_BUSY_REACTION_MS)
			epd_die(&panel->epd, "BUSY ignored the refresh, "
				"check the wiring");
		if (epd_is_busy(&panel->epd))
			pp213c_enter(panel, PP213C_REFRESHING);
		break;
	case PP213C_REFRESHING:
		if (elapsed > PP213C_REFRESH_TIMEOUT_MS)
			epd_die(&panel->epd, "refresh never finished");
		if (epd_is_busy(&panel->epd))
			break;
		panel->finished_ms = epd_now_ms();
		pp213c_enter(panel, PP213C_IDLE);
		break;
	}
}

static inline void pp213c_hold_in_reset(struct pp213c *panel)
{
	gpio_line_set_value(panel->epd.rst, 0);
	gpio_line_set_value(panel->epd.dc, 0);
}

#endif /* PIXPAPER_213_C_H */
