/*
 * Author: Wig Cheng <onlywig@gmail.com>
 * Date: 2026-11-29
 *
 * Video player for Kakip (RZ/V2H): GPIO through common/gpiod_compat.h
 * (libgpiod 1.x or 2.x). Shared SPI/EPD/player logic lives in video_app.h.
 *
 * Kernel 6.1 has the header SPI on bus 1; on 5.10 build with
 * make EXTRA_CFLAGS='-DEPD_SPI_DEVICE=\"/dev/spidev0.0\"'.
 */
#include <stdio.h>
#include <stdlib.h>
#include "../../../../common/gpiod_compat.h"

#ifndef EPD_SPI_DEVICE
#define EPD_SPI_DEVICE "/dev/spidev1.0"
#endif
#define EPD_GPIO_CHIP_LABEL "10410000.pinctrl"

#define EPD_DC_PIN 60
#define EPD_RST_PIN 87
#define EPD_BUSY_PIN 91

struct gpio_chip *chip;
struct gpio_line *epd_dc_line, *epd_rst_line, *epd_busy_line;

#define epd_dc_set(v)    gpio_line_set_value(epd_dc_line, (v))
#define epd_rst_set(v)   gpio_line_set_value(epd_rst_line, (v))
#define epd_busy_get()   gpio_line_get_value(epd_busy_line)

static int epd_gpio_init(void) {
	chip = gpio_chip_open_by_label(EPD_GPIO_CHIP_LABEL);
	if (!chip) {
		perror("Error opening GPIO chip");
		return -1;
	}

	epd_dc_line   = gpio_line_request_output(chip, EPD_DC_PIN,   "epd_dc", 0);
	epd_rst_line  = gpio_line_request_output(chip, EPD_RST_PIN,  "epd_rst", 0);
	epd_busy_line = gpio_line_request_input(chip,  EPD_BUSY_PIN, "epd_busy");

	if (!epd_dc_line || !epd_rst_line || !epd_busy_line) {
		perror("Error requesting GPIO lines");
		gpio_chip_close(chip);
		return -1;
	}

	return 0;
}

static void epd_gpio_release(void) {
	gpio_line_release(epd_dc_line);
	gpio_line_release(epd_rst_line);
	gpio_line_release(epd_busy_line);
	gpio_chip_close(chip);
}

#include "video_app.h"
