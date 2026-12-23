/*
 * Author: Jason Yang <jason98166@gmail.com>
 * Date: 2026-12-23
 *
 * Pin numbers on the 40-pin header to GPIO lines, with a table per board.
 */

#ifndef HEADER_PINS_H
#define HEADER_PINS_H

#include "epd_spi.h"

struct header_pin {
	unsigned int pin, line;
};

static inline unsigned int header_line(const struct header_pin *header,
				       unsigned int pin)
{
	for (; header->pin; header++) {
		if (header->pin == pin)
			return header->line;
	}
	fprintf(stderr, "pin %u is not a free GPIO on the header\n", pin);
	exit(2);
}

static inline struct epd_pins header_lines(const struct header_pin *header,
					   struct epd_pins pins)
{
	return (struct epd_pins) {
		.dc = header_line(header, pins.dc),
		.rst = header_line(header, pins.rst),
		.busy = header_line(header, pins.busy),
	};
}

#endif /* HEADER_PINS_H */
