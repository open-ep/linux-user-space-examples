#ifndef STORY_H
#define STORY_H

#include <sys/mman.h>
#include <sys/stat.h>

#include "../../../../common/2.13/color.h"
#include "../../../../common/2.13/mono.h"

#define EPDS_MAGIC "EPDS"
#define EPDS_VERSION 1
#define EPDS_MAX_SCENES 64

struct epds_hdr {
	char magic[4];
	uint16_t version, scene_count;
	uint16_t color_start_scene, stretch_scene, color_done_scene;
	uint16_t frame_ms;
	uint32_t mono_frame_count;
};

struct epds_scene {
	char name[16];
	uint32_t first_frame, frame_count, ms, full_refresh;
};

_Static_assert(sizeof(struct epds_hdr) == 20, "written by story2epd.py");
_Static_assert(sizeof(struct epds_scene) == 32, "written by story2epd.py");

struct story {
	const struct epds_hdr *header;
	const struct epds_scene *scenes;
	const uint8_t *mono_frames, *color_outline, *color_finished;
	uint32_t scene_start_ms[EPDS_MAX_SCENES];
	uint32_t color_start_ms, end_ms;
};

struct story_view {
	int scene;
	uint32_t frame;
};

static const void *story_map_file(const char *path, size_t *size)
{
	int fd = open(path, O_RDONLY);
	void *data = MAP_FAILED;
	struct stat st;

	if (fd >= 0 && !fstat(fd, &st)) {
		*size = st.st_size;
		data = mmap(NULL, *size, PROT_READ, MAP_PRIVATE, fd, 0);
	}
	if (fd >= 0)
		close(fd);
	return data == MAP_FAILED ? NULL : data;
}

static bool story_is_valid(const struct epds_hdr *h, size_t size)
{
	return size > sizeof(*h) && !memcmp(h->magic, EPDS_MAGIC, 4) &&
	       h->version == EPDS_VERSION && h->scene_count <= EPDS_MAX_SCENES &&
	       h->color_start_scene < h->stretch_scene &&
	       h->stretch_scene < h->color_done_scene &&
	       h->color_done_scene < h->scene_count &&
	       size == sizeof(*h) + h->scene_count * sizeof(struct epds_scene) +
		       h->mono_frame_count * PP213M_FRAME_BYTES + 2 * PP213C_IMAGE_BYTES;
}

static bool story_load(struct story *s, const char *path)
{
	size_t size;

	s->header = story_map_file(path, &size);
	if (!s->header) {
		perror(path);
		return false;
	}
	if (!story_is_valid(s->header, size)) {
		fprintf(stderr, "%s: not a story for these panels\n", path);
		return false;
	}
	s->scenes = (const struct epds_scene *)(s->header + 1);
	s->mono_frames = (const uint8_t *)(s->scenes + s->header->scene_count);
	s->color_outline = s->mono_frames +
			   s->header->mono_frame_count * PP213M_FRAME_BYTES;
	s->color_finished = s->color_outline + PP213C_IMAGE_BYTES;
	return true;
}

static bool story_fit_to_refresh(struct story *s, uint32_t refresh_ms)
{
	const struct epds_hdr *h = s->header;
	uint32_t others_ms = 0, now = 0;

	for (int i = h->color_start_scene + 1; i <= h->color_done_scene; i++)
		if (i != h->stretch_scene)
			others_ms += s->scenes[i].ms;
	if (refresh_ms < others_ms) {
		fprintf(stderr, "color refresh took %u ms, the scenes during it "
			"need %u ms\n", refresh_ms, others_ms);
		return false;
	}

	for (int i = 0; i < h->scene_count; i++) {
		s->scene_start_ms[i] = now;
		now += i == h->stretch_scene ? refresh_ms - others_ms
					     : s->scenes[i].ms;
	}
	s->color_start_ms = s->scene_start_ms[h->color_start_scene + 1];
	s->end_ms = now;
	return true;
}

static struct story_view story_view_at(const struct story *s, uint32_t ms)
{
	struct story_view view = { .scene = s->header->scene_count - 1 };
	const struct epds_scene *scene;
	uint32_t n;

	while (s->scene_start_ms[view.scene] > ms)
		view.scene--;
	scene = &s->scenes[view.scene];
	n = (ms - s->scene_start_ms[view.scene]) % scene->ms / s->header->frame_ms;
	view.frame = scene->first_frame +
		     (n < scene->frame_count ? n : scene->frame_count - 1);
	return view;
}

static const uint8_t *story_mono_frame(const struct story *s, uint32_t frame)
{
	return s->mono_frames + frame * PP213M_FRAME_BYTES;
}

#endif /* STORY_H */
