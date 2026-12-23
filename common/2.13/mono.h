/*
 * Author: Jason Yang <jason98166@gmail.com>
 * Date: 2026-12-22
 *
 * 2.13" mono PixPaper (SSD1680): full refresh and fast partial frames.
 */

#ifndef PIXPAPER_213_M_H
#define PIXPAPER_213_M_H

#include "../epd_spi.h"

#define PP213M_GATES 250
#define PP213M_BYTES_PER_GATE 16
#define PP213M_FRAME_BYTES (PP213M_GATES * PP213M_BYTES_PER_GATE)
#define PP213M_LAST_GATE (PP213M_GATES - 1)
#define PP213M_TIMEOUT_MS 10000

enum {
	SSD1680_DRIVER_OUTPUT = 0x01,
	SSD1680_GATE_VOLTAGE = 0x03,
	SSD1680_SOURCE_VOLTAGE = 0x04,
	SSD1680_DATA_ENTRY_MODE = 0x11,
	SSD1680_SOFTWARE_RESET = 0x12,
	SSD1680_TEMPERATURE_SENSOR = 0x18,
	SSD1680_ACTIVATE = 0x20,
	SSD1680_UPDATE_CONTROL_1 = 0x21,
	SSD1680_UPDATE_CONTROL_2 = 0x22,
	SSD1680_WRITE_NEW_RAM = 0x24,
	SSD1680_WRITE_OLD_RAM = 0x26,
	SSD1680_VCOM = 0x2C,
	SSD1680_WRITE_LUT = 0x32,
	SSD1680_DISPLAY_OPTION = 0x37,
	SSD1680_BORDER = 0x3C,
	SSD1680_END_OPTION = 0x3F,
	SSD1680_RAM_X_WINDOW = 0x44,
	SSD1680_RAM_Y_WINDOW = 0x45,
	SSD1680_RAM_X_COUNTER = 0x4E,
	SSD1680_RAM_Y_COUNTER = 0x4F,
};

enum ssd1680_update {
	SSD1680_POWER_OFF = 0x03,
	SSD1680_DISPLAY_KEEP_POWER = 0x0C,
	SSD1680_POWER_ON = 0xC0,
	SSD1680_FULL_REFRESH = 0xF7,
};

enum {
	SSD1680_Y_DECREMENT_X_INCREMENT = 0x01,
	SSD1680_INTERNAL_SENSOR = 0x80,
	SSD1680_BORDER_FULL = 0x05,
	SSD1680_BORDER_PARTIAL = 0x80,
	SSD1680_RAM_PING_PONG = 0x40,
};

enum ssd1680_transition {
	SSD1680_BLACK_TO_BLACK,
	SSD1680_BLACK_TO_WHITE,
	SSD1680_WHITE_TO_BLACK,
	SSD1680_WHITE_TO_WHITE,
};

struct ssd1680_lut {
	uint8_t voltage[5][12];
	uint8_t phase[12][7];
	uint8_t frame_rate[6];
	uint8_t gate_on[3];
};

_Static_assert(sizeof(struct ssd1680_lut) == 153, "SSD1680 LUT size");

struct pp213m {
	struct epd_spi epd;
	uint8_t drive_frames;
	uint8_t clean_frames;
	uint8_t frame_rate;
	bool partial;
};

#define PP213M_DEFAULTS {						\
	.epd = { .name = "mono", .speed_hz = 5000000,			\
		 .busy_level = 1 },					\
	.drive_frames = 8,						\
	.clean_frames = 16,						\
	.frame_rate = 3,						\
}

static inline void pp213m_wait(struct pp213m *panel)
{
	epd_wait_until_idle(&panel->epd, PP213M_TIMEOUT_MS);
}

static inline void pp213m_update(struct pp213m *panel,
				 enum ssd1680_update sequence)
{
	epd_write_reg(&panel->epd, SSD1680_UPDATE_CONTROL_2, sequence);
	epd_write_command(&panel->epd, SSD1680_ACTIVATE);
	pp213m_wait(panel);
}

static inline void pp213m_write_ram(struct pp213m *panel, uint8_t ram,
				    const uint8_t *frame)
{
	epd_write_reg(&panel->epd, SSD1680_RAM_X_COUNTER, 0);
	epd_write_reg(&panel->epd, SSD1680_RAM_Y_COUNTER, PP213M_LAST_GATE, 0);
	epd_write_command(&panel->epd, ram);
	epd_write_data(&panel->epd, frame, PP213M_FRAME_BYTES);
}

static inline void pp213m_set_geometry(struct pp213m *panel)
{
	struct epd_spi *epd = &panel->epd;

	epd_write_reg(epd, SSD1680_DRIVER_OUTPUT, PP213M_LAST_GATE, 0, 0);
	epd_write_reg(epd, SSD1680_DATA_ENTRY_MODE,
		      SSD1680_Y_DECREMENT_X_INCREMENT);
	epd_write_reg(epd, SSD1680_UPDATE_CONTROL_1, 0x00, 0x80);
	epd_write_reg(epd, SSD1680_TEMPERATURE_SENSOR, SSD1680_INTERNAL_SENSOR);
	epd_write_reg(epd, SSD1680_RAM_X_WINDOW, 0, PP213M_BYTES_PER_GATE - 1);
	epd_write_reg(epd, SSD1680_RAM_Y_WINDOW, PP213M_LAST_GATE, 0, 0, 0);
}

static inline void pp213m_power_off(struct pp213m *panel)
{
	if (panel->partial)
		pp213m_update(panel, SSD1680_POWER_OFF);
	panel->partial = false;
}

static inline void pp213m_show_full(struct pp213m *panel, const uint8_t *frame)
{
	pp213m_power_off(panel);

	epd_sleep_ms(50);
	epd_hw_reset(&panel->epd, 50);
	pp213m_wait(panel);
	epd_write_command(&panel->epd, SSD1680_SOFTWARE_RESET);
	pp213m_wait(panel);
	pp213m_set_geometry(panel);
	epd_write_reg(&panel->epd, SSD1680_BORDER, SSD1680_BORDER_FULL);
	pp213m_wait(panel);

	pp213m_write_ram(panel, SSD1680_WRITE_NEW_RAM, frame);
	pp213m_write_ram(panel, SSD1680_WRITE_OLD_RAM, frame);
	pp213m_update(panel, SSD1680_FULL_REFRESH);
}

static inline void pp213m_write_lut(struct pp213m *panel, uint8_t drive_frames,
				    bool drive_unchanged_pixels)
{
	struct ssd1680_lut lut = {
		.voltage = {
			[SSD1680_BLACK_TO_BLACK] = { 0x00, 0x40 },
			[SSD1680_BLACK_TO_WHITE] = { 0x80, 0x80 },
			[SSD1680_WHITE_TO_BLACK] = { 0x40, 0x40 },
			[SSD1680_WHITE_TO_WHITE] = { 0x00, 0x80 },
		},
		.phase = { { drive_frames }, { 1 }, { 1 } },
	};

	if (drive_unchanged_pixels) {
		lut.voltage[SSD1680_BLACK_TO_BLACK][0] = 0x40;
		lut.voltage[SSD1680_WHITE_TO_WHITE][0] = 0x80;
	}
	memset(lut.frame_rate, panel->frame_rate << 4 | panel->frame_rate,
	       sizeof(lut.frame_rate));
	epd_write_command(&panel->epd, SSD1680_WRITE_LUT);
	epd_write_data(&panel->epd, &lut, sizeof(lut));
	pp213m_wait(panel);
}

static inline void pp213m_load_partial_waveform(struct pp213m *panel)
{
	struct epd_spi *epd = &panel->epd;

	pp213m_write_lut(panel, panel->drive_frames, false);
	epd_write_reg(epd, SSD1680_END_OPTION, 0x22);
	epd_write_reg(epd, SSD1680_GATE_VOLTAGE, 0x17);
	epd_write_reg(epd, SSD1680_SOURCE_VOLTAGE, 0x41, 0x00, 0x32);
	epd_write_reg(epd, SSD1680_VCOM, 0x36);
}

static inline void pp213m_begin_partial(struct pp213m *panel)
{
	epd_hw_reset(&panel->epd, 2);
	pp213m_set_geometry(panel);
	pp213m_load_partial_waveform(panel);
	epd_write_reg(&panel->epd, SSD1680_DISPLAY_OPTION, 0, 0, 0, 0, 0,
		      SSD1680_RAM_PING_PONG, 0, 0, 0, 0);
	epd_write_reg(&panel->epd, SSD1680_BORDER, SSD1680_BORDER_PARTIAL);
	pp213m_update(panel, SSD1680_POWER_ON);
	panel->partial = true;
}

static inline void pp213m_show_partial(struct pp213m *panel,
				       const uint8_t *frame)
{
	if (!panel->partial)
		pp213m_begin_partial(panel);
	pp213m_write_ram(panel, SSD1680_WRITE_NEW_RAM, frame);
	pp213m_update(panel, SSD1680_DISPLAY_KEEP_POWER);
}

static inline void pp213m_show_clean(struct pp213m *panel,
				     const uint8_t *frame)
{
	if (!panel->partial)
		pp213m_begin_partial(panel);
	pp213m_write_lut(panel, panel->clean_frames, true);
	pp213m_show_partial(panel, frame);
	pp213m_write_lut(panel, panel->drive_frames, false);
}

#endif /* PIXPAPER_213_M_H */
