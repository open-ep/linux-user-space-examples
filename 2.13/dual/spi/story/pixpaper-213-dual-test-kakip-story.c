/*
 * Author: Jason Yang <jason98166@gmail.com>
 * Date: 2026-12-22
 *
 * Kakip (RZ/V2H): a story on a mono and a 4-color 2.13" PixPaper side by side.
 */

#include "../../../../common/boards/kakip.h"
#include "../../../../common/gpiod_compat.h"
#include "story_app.h"

int main(int argc, char **argv)
{
	const struct board kakip = {
		.gpiochip = KAKIP_GPIOCHIP,
		.header_pins = kakip_header,
		.mono = { KAKIP_SPI_CE0, { .dc = 29, .rst = 31, .busy = 37 } },
		.color = { KAKIP_SPI_CE1, { .dc = 15, .rst = 16, .busy = 18 } },
	};

	return story_main(argc, argv, kakip);
}
