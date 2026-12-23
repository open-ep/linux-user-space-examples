#ifndef STORY_APP_H
#define STORY_APP_H

#include <getopt.h>

#include "../../../../common/header_pins.h"
#include "player.h"

struct panel_wiring {
	const char *spidev;
	struct epd_pins pins;
};

struct board {
	const char *gpiochip;
	const struct header_pin *header_pins;
	struct panel_wiring mono, color;
};

static _Noreturn void usage(const char *program, const struct board *b,
			    int status)
{
	const struct pp213m defaults = PP213M_DEFAULTS;

	fprintf(status ? stderr : stdout,
		"usage: %s [options] <story.epds>\n"
		"  --mono-dev DEV           (%s)\n"
		"  --mono-pins DC,RST,BUSY  pins on the header (%u,%u,%u)\n"
		"  --color-dev DEV          (%s)\n"
		"  --color-pins DC,RST,BUSY pins on the header (%u,%u,%u)\n"
		"  --spi HZ                 (%u)\n"
		"  --tp N                   mono drive frames, 1-255 (%u)\n"
		"  --clean N                same for the first frame of a scene, which\n"
		"                           reduces the ghosting, 0 = off (%u)\n"
		"  --fr N                   mono frame rate code, 0-7 (%u)\n"
		"  --loop                   repeat the story until Ctrl-C\n",
		program, b->mono.spidev, b->mono.pins.dc, b->mono.pins.rst,
		b->mono.pins.busy, b->color.spidev, b->color.pins.dc,
		b->color.pins.rst, b->color.pins.busy,
		defaults.epd.speed_hz, defaults.drive_frames,
		defaults.clean_frames, defaults.frame_rate);
	exit(status);
}

static unsigned int parse_number(const char *text, unsigned int min,
				 unsigned int max)
{
	char *end;
	unsigned long value = strtoul(text, &end, 0);

	if (!*text || *end || value < min || value > max) {
		fprintf(stderr, "'%s' is not a number from %u to %u\n", text,
			min, max);
		exit(2);
	}
	return value;
}

static struct epd_pins parse_pins(const char *text)
{
	struct epd_pins pins;
	char extra;

	if (sscanf(text, "%u,%u,%u%c", &pins.dc, &pins.rst, &pins.busy,
		   &extra) != 3) {
		fprintf(stderr, "'%s' is not DC,RST,BUSY\n", text);
		exit(2);
	}
	return pins;
}

static const char *parse_options(int argc, char **argv, struct board *b,
				 bool *loop)
{
	enum { MONO_DEV, MONO_PINS, COLOR_DEV, COLOR_PINS, SPI, TP, CLEAN, FR,
	       LOOP, HELP };
	static const struct option long_options[] = {
		{ "mono-dev", required_argument, NULL, MONO_DEV },
		{ "mono-pins", required_argument, NULL, MONO_PINS },
		{ "color-dev", required_argument, NULL, COLOR_DEV },
		{ "color-pins", required_argument, NULL, COLOR_PINS },
		{ "spi", required_argument, NULL, SPI },
		{ "tp", required_argument, NULL, TP },
		{ "clean", required_argument, NULL, CLEAN },
		{ "fr", required_argument, NULL, FR },
		{ "loop", no_argument, NULL, LOOP },
		{ "help", no_argument, NULL, HELP },
		{ 0 }
	};
	const struct board default_board = *b;
	int option;

	while ((option = getopt_long(argc, argv, "", long_options, NULL)) != -1) {
		switch (option) {
		case MONO_DEV:	 b->mono.spidev = optarg; break;
		case MONO_PINS:	 b->mono.pins = parse_pins(optarg); break;
		case COLOR_DEV:	 b->color.spidev = optarg; break;
		case COLOR_PINS: b->color.pins = parse_pins(optarg); break;
		case SPI:
			mono.epd.speed_hz = parse_number(optarg, 1, 50000000);
			color.epd.speed_hz = mono.epd.speed_hz;
			break;
		case TP:	 mono.drive_frames = parse_number(optarg, 1, 255); break;
		case CLEAN:	 mono.clean_frames = parse_number(optarg, 0, 255); break;
		case FR:	 mono.frame_rate = parse_number(optarg, 0, 7); break;
		case LOOP:	 *loop = true; break;
		case HELP:	 usage(argv[0], &default_board, 0);
		default:	 usage(argv[0], &default_board, 2);
		}
	}
	if (optind != argc - 1)
		usage(argv[0], &default_board, 2);
	return argv[optind];
}

static bool open_panels(const struct board *b, struct gpio_chip *chip)
{
	const struct epd_pins mono_lines = header_lines(b->header_pins, b->mono.pins);
	const struct epd_pins color_lines = header_lines(b->header_pins, b->color.pins);

	if (!epd_open(&mono.epd, b->mono.spidev, chip, &mono_lines))
		return false;
	if (!epd_open(&color.epd, b->color.spidev, chip, &color_lines)) {
		epd_close(&mono.epd);
		return false;
	}
	return true;
}

static int story_main(int argc, char **argv, struct board board)
{
	bool loop = false;
	const char *path = parse_options(argc, argv, &board, &loop);
	struct story story;
	struct gpio_chip *chip;
	bool played = false;

	setvbuf(stdout, NULL, _IOLBF, 0);
	if (!story_load(&story, path))
		return 1;
	chip = gpio_chip_open_by_label(board.gpiochip);
	if (!chip)
		perror(board.gpiochip);
	if (chip && open_panels(&board, chip)) {
		played = play(&story, loop);
		epd_close(&mono.epd);
		epd_close(&color.epd);
	}
	gpio_chip_close(chip);
	return played ? 0 : 1;
}

#endif /* STORY_APP_H */
