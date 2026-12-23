/*
 * Author: Jason Yang <jason98166@gmail.com>
 * Date: 2026-12-22
 *
 * E-paper panels on spidev with DC, RST and BUSY lines, several at a time.
 */

#ifndef EPD_SPI_H
#define EPD_SPI_H

#include <errno.h>
#include <fcntl.h>
#include <linux/spi/spidev.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#include "gpiod_compat.h"

#define SPIDEV_DEFAULT_BUFSIZ 4096

struct epd_pins {
	unsigned int dc, rst, busy;
};

struct epd_spi {
	const char *name;
	uint32_t speed_hz;
	int busy_level;
	void (*while_busy)(void);
	int fd;
	struct gpio_line *dc, *rst, *busy;
};

static inline void epd_sleep_us(unsigned int us)
{
	struct timespec ts = { us / 1000000, (us % 1000000) * 1000L };

	while (nanosleep(&ts, &ts) < 0 && errno == EINTR)
		continue;
}

static inline void epd_sleep_ms(unsigned int ms)
{
	epd_sleep_us(ms * 1000);
}

static inline uint64_t epd_now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static inline void epd_die(const struct epd_spi *epd, const char *reason)
{
	fprintf(stderr, "%s panel: %s\n", epd->name, reason);
	exit(1);
}

static inline void epd_close(struct epd_spi *epd)
{
	gpio_line_release(epd->dc);
	gpio_line_release(epd->rst);
	gpio_line_release(epd->busy);
	if (epd->fd >= 0)
		close(epd->fd);
}

static inline bool epd_open(struct epd_spi *epd, const char *spidev,
			    struct gpio_chip *chip, const struct epd_pins *pins)
{
	uint8_t mode = SPI_MODE_0;

	epd->dc = epd->rst = epd->busy = NULL;
	epd->fd = open(spidev, O_RDWR);
	if (epd->fd < 0 || ioctl(epd->fd, SPI_IOC_WR_MODE, &mode) < 0 ||
	    ioctl(epd->fd, SPI_IOC_WR_MAX_SPEED_HZ, &epd->speed_hz) < 0) {
		perror(spidev);
		epd_close(epd);
		return false;
	}
	epd->dc = gpio_line_request_output(chip, pins->dc, "epd_dc", 0);
	epd->rst = gpio_line_request_output(chip, pins->rst, "epd_rst", 1);
	epd->busy = gpio_line_request_input(chip, pins->busy, "epd_busy");
	if (!epd->dc || !epd->rst || !epd->busy) {
		fprintf(stderr, "%s panel: lines %u,%u,%u: %s\n", epd->name,
			pins->dc, pins->rst, pins->busy, strerror(errno));
		epd_close(epd);
		return false;
	}
	return true;
}

static inline void epd_transfer(struct epd_spi *epd, const uint8_t *data,
				size_t len)
{
	sigset_t all_signals, previous;

	sigfillset(&all_signals);
	sigprocmask(SIG_BLOCK, &all_signals, &previous);
	while (len) {
		size_t chunk = len < SPIDEV_DEFAULT_BUFSIZ ? len
							   : SPIDEV_DEFAULT_BUFSIZ;
		struct spi_ioc_transfer transfer = {
			.tx_buf = (unsigned long)data,
			.len = chunk,
			.speed_hz = epd->speed_hz,
			.bits_per_word = 8,
		};

		if (ioctl(epd->fd, SPI_IOC_MESSAGE(1), &transfer) < 0)
			epd_die(epd, strerror(errno));
		data += chunk;
		len -= chunk;
	}
	sigprocmask(SIG_SETMASK, &previous, NULL);
}

static inline void epd_write_command(struct epd_spi *epd, uint8_t command)
{
	gpio_line_set_value(epd->dc, 0);
	epd_sleep_us(1);
	epd_transfer(epd, &command, 1);
}

static inline void epd_write_data(struct epd_spi *epd, const void *data,
				  size_t len)
{
	gpio_line_set_value(epd->dc, 1);
	epd_sleep_us(1);
	epd_transfer(epd, data, len);
}

#define epd_write_reg(epd, reg, ...) do {			\
	const uint8_t values[] = { __VA_ARGS__ };		\
	epd_write_command(epd, reg);				\
	epd_write_data(epd, values, sizeof(values));		\
} while (0)

static inline bool epd_is_busy(struct epd_spi *epd)
{
	int level = gpio_line_get_value(epd->busy);

	if (level < 0)
		epd_die(epd, "cannot read BUSY");
	return level == epd->busy_level;
}

static inline void epd_wait_until_idle(struct epd_spi *epd,
				       unsigned int timeout_ms)
{
	uint64_t deadline = epd_now_ms() + timeout_ms;

	epd_sleep_ms(2);
	while (epd_is_busy(epd)) {
		if (epd_now_ms() > deadline)
			epd_die(epd, "still busy, check the BUSY line");
		if (epd->while_busy)
			epd->while_busy();
		epd_sleep_us(500);
	}
}

static inline void epd_hw_reset(struct epd_spi *epd, unsigned int ms)
{
	gpio_line_set_value(epd->rst, 0);
	epd_sleep_ms(ms);
	gpio_line_set_value(epd->rst, 1);
	epd_sleep_ms(ms);
}

#endif /* EPD_SPI_H */
