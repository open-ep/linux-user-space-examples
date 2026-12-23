#ifndef PLAYER_H
#define PLAYER_H

#include <signal.h>

#include "story.h"

#define PAUSE_BETWEEN_RUNS_MS 10000

static struct pp213m mono = PP213M_DEFAULTS;
static struct pp213c color = PP213C_DEFAULTS;
static uint64_t color_due_ms = UINT64_MAX;
static volatile sig_atomic_t stop;

static void request_stop(int signal)
{
	(void)signal;
	stop = 1;
}

static void advance_color(void)
{
	if (epd_now_ms() >= color_due_ms) {
		color_due_ms = UINT64_MAX;
		pp213c_start_refresh(&color);
	}
	pp213c_poll(&color);
}

static uint32_t finish_color_refresh(void)
{
	while (color.state != PP213C_IDLE) {
		advance_color();
		epd_sleep_us(500);
	}
	return color.finished_ms - color.started_ms;
}

static uint32_t show_opening(const struct story *s)
{
	uint32_t refresh_ms;

	pp213c_load(&color, s->color_outline);
	pp213c_start_refresh(&color);
	pp213m_show_full(&mono, story_mono_frame(s, 0));
	refresh_ms = finish_color_refresh();
	if (!stop)
		pp213c_load(&color, s->color_finished);
	return refresh_ms;
}

static uint32_t show_partial(const uint8_t *frame)
{
	uint64_t started = epd_now_ms();

	pp213m_show_partial(&mono, frame);
	return epd_now_ms() - started;
}

static void play_scenes(const struct story *s)
{
	struct story_view shown = { .scene = -1 };
	uint32_t partial_ms = 0;
	uint64_t started;

	pp213m_begin_partial(&mono);
	started = epd_now_ms();
	color_due_ms = started + s->color_start_ms;

	while (!stop) {
		uint32_t now = epd_now_ms() - started;
		uint32_t visible_at = now + partial_ms;
		struct story_view next;
		const uint8_t *frame;
		bool new_scene;

		if (visible_at >= s->end_ms)
			break;
		next = story_view_at(s, visible_at);
		new_scene = next.scene != shown.scene;
		if (!new_scene && next.frame == shown.frame) {
			advance_color();
			epd_sleep_us(500);
			continue;
		}

		frame = story_mono_frame(s, next.frame);
		if (new_scene)
			printf("%7.2f s  %.16s\n", now / 1000.0,
			       s->scenes[next.scene].name);
		if (new_scene && s->scenes[next.scene].full_refresh) {
			pp213m_show_full(&mono, frame);
			pp213m_begin_partial(&mono);
		} else if (new_scene && mono.clean_frames) {
			pp213m_show_clean(&mono, frame);
		} else {
			partial_ms = show_partial(frame);
		}
		shown = next;
	}

	color_due_ms = UINT64_MAX;
	finish_color_refresh();
}

static void pause_between_runs(void)
{
	uint64_t end = epd_now_ms() + PAUSE_BETWEEN_RUNS_MS;

	while (!stop && epd_now_ms() < end)
		epd_sleep_ms(20);
}

static bool play(struct story *s, bool loop)
{
	bool fits;

	mono.epd.while_busy = advance_color;
	signal(SIGINT, request_stop);
	signal(SIGTERM, request_stop);

	do {
		fits = story_fit_to_refresh(s, show_opening(s));
		if (!fits)
			break;
		play_scenes(s);
		if (loop)
			pause_between_runs();
	} while (loop && !stop);

	pp213m_power_off(&mono);
	finish_color_refresh();
	pp213c_hold_in_reset(&color);
	return fits;
}

#endif /* PLAYER_H */
