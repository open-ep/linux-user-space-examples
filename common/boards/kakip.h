/*
 * Author: Jason Yang <jason98166@gmail.com>
 * Date: 2026-12-23
 *
 * Kakip (RZ/V2H): SPI devices and free GPIOs on the 40-pin header.
 */

#ifndef KAKIP_H
#define KAKIP_H

#include "../header_pins.h"

#define KAKIP_SPI_CE0 "/dev/spidev1.0"
#define KAKIP_SPI_CE1 "/dev/spidev1.1"
#define KAKIP_GPIOCHIP "10410000.pinctrl"

static const struct header_pin kakip_header[] = {
	{ .pin = 7, .line = 57 },
	{ .pin = 11, .line = 67 },
	{ .pin = 12, .line = 77 },
	{ .pin = 13, .line = 92 },
	{ .pin = 15, .line = 88 },
	{ .pin = 16, .line = 93 },
	{ .pin = 18, .line = 89 },
	{ .pin = 22, .line = 90 },
	{ .pin = 29, .line = 60 },
	{ .pin = 31, .line = 87 },
	{ .pin = 32, .line = 84 },
	{ .pin = 33, .line = 85 },
	{ .pin = 35, .line = 78 },
	{ .pin = 36, .line = 66 },
	{ .pin = 37, .line = 91 },
	{ .pin = 38, .line = 86 },
	{ .pin = 40, .line = 79 },
	{ 0 }
};

#endif /* KAKIP_H */
