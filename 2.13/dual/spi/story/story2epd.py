#!/usr/bin/env python3
"""Convert the GIFs and PNGs of a story into an .epds file for both panels."""
import argparse
import json
import struct
import sys
from bisect import bisect
from dataclasses import dataclass
from itertools import accumulate
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps, ImageSequence

WIDTH, HEIGHT = 250, 122
RAM_HEIGHT = 128

BLACK_WHITE = [0, 0, 0, 255, 255, 255]
YELLOW_RED = [255, 255, 0, 255, 0, 0]
WHITE = 1

EPDS_MAGIC = b"EPDS"
EPDS_VERSION = 1
EPDS_MAX_SCENES = 64
HEADER = struct.Struct("<4s6HI")
SCENE = struct.Struct("<16s4I")


@dataclass(frozen=True)
class Scene:
    name: str
    frames: list
    ms: int
    cue: str = ""
    stretch: bool = False
    full_refresh: bool = False


@dataclass(frozen=True)
class Story:
    scenes: list
    outline: Image.Image
    finished: Image.Image
    frame_ms: int
    color_refresh_ms: int

    def _only_scene_with(self, key, value):
        found = [i for i, scene in enumerate(self.scenes)
                 if getattr(scene, key) == value]
        if len(found) != 1:
            raise ValueError(f"need exactly one scene with {key} {value}, "
                             f"found {len(found)}")
        return found[0]

    @property
    def color_start_scene(self):
        return self._only_scene_with("cue", "color_refresh")

    @property
    def stretch_scene(self):
        return self._only_scene_with("stretch", True)

    @property
    def color_done_scene(self):
        return self._only_scene_with("cue", "color_done")

    def scene_lengths(self):
        lengths = [s.ms for s in self.scenes]
        during_refresh = slice(self.color_start_scene + 1,
                               self.color_done_scene + 1)
        spare_ms = self.color_refresh_ms - sum(lengths[during_refresh])
        lengths[self.stretch_scene] += spare_ms
        return lengths

    def check(self):
        if len(self.scenes) > EPDS_MAX_SCENES:
            raise ValueError(f"more than {EPDS_MAX_SCENES} scenes")
        for scene in self.scenes:
            if scene.ms < self.frame_ms:
                raise ValueError(f"{scene.name} is shorter than "
                                 f"{self.frame_ms} ms")
        if not (self.color_start_scene < self.stretch_scene
                < self.color_done_scene):
            raise ValueError("the stretch scene must be after color_refresh "
                             "and before color_done")
        too_long_ms = -self.scene_lengths()[self.stretch_scene]
        if too_long_ms > 0:
            raise ValueError(f"the scenes during the color refresh are "
                             f"{too_long_ms} ms too long")


def nearest_inks(image, path, inks):
    if image.size != (WIDTH, HEIGHT):
        raise ValueError(f"{path} is {image.width}x{image.height}, "
                         f"must be {WIDTH}x{HEIGHT}")
    paper = Image.new("RGBA", image.size, "white")
    paper.alpha_composite(image.convert("RGBA"))
    palette = Image.new("P", (1, 1))
    unused_entries = 256 - len(inks) // 3
    palette.putpalette(inks + inks[:3] * unused_entries)
    return paper.convert("RGB").quantize(palette=palette, dither=Image.NONE)


def load_picture(path):
    with Image.open(path) as image:
        return nearest_inks(image, path, BLACK_WHITE + YELLOW_RED)


def load_scene(folder, frame_ms, gif, **options):
    pictures, durations = [], []
    with Image.open(folder / gif) as image:
        for frame in ImageSequence.Iterator(image):
            pictures.append(nearest_inks(frame, folder / gif, BLACK_WHITE))
            durations.append(frame.info.get("duration", 0))
    ends = list(accumulate(durations))
    ms = int(ends[-1])
    frames = pictures
    if len(pictures) > 1:
        frames = [pictures[bisect(ends, time)]
                  for time in range(0, ms, frame_ms)]
    return Scene(Path(gif).stem, frames, ms, **options)


def load_story(path):
    config = json.loads(path.read_text(encoding="utf-8"))
    color = config.pop("color")
    scenes = [load_scene(path.parent, config["frame_ms"], **entry)
              for entry in config.pop("scenes")]
    story = Story(scenes, load_picture(path.parent / color["outline"]),
                  load_picture(path.parent / color["finished"]), **config)
    story.check()
    return story


def panel_ram(picture, direction, packing):
    ram = Image.new("P", (WIDTH, RAM_HEIGHT), WHITE)
    ram.paste(picture)
    return ram.transpose(direction).tobytes("raw", packing)


def mono_ram(picture):
    return panel_ram(picture, Image.TRANSPOSE, "P;1")


def color_ram(picture):
    return panel_ram(picture, Image.ROTATE_90, "P;2")


def pack(story):
    table, mono = [], []
    for scene in story.scenes:
        table.append(SCENE.pack(scene.name.encode(), len(mono),
                                len(scene.frames), scene.ms,
                                scene.full_refresh))
        mono += map(mono_ram, scene.frames)
    color = map(color_ram, (story.outline, story.finished))
    header = HEADER.pack(EPDS_MAGIC, EPDS_VERSION, len(table),
                         story.color_start_scene, story.stretch_scene,
                         story.color_done_scene, story.frame_ms, len(mono))
    return b"".join([header, *table, *mono, *color])


def preview_frames(story):
    zoom, margin, caption_height = 2, 16, 30
    panel_width, panel_height = WIDTH * zoom, HEIGHT * zoom
    font = ImageFont.load_default()
    lengths = story.scene_lengths()
    *starts, end = accumulate(lengths, initial=0)
    color_start = starts[story.color_start_scene + 1]
    color_done = color_start + story.color_refresh_ms

    for now in range(0, end, story.frame_ms):
        i = bisect(starts, now) - 1
        scene, elapsed = story.scenes[i], now - starts[i]
        flash = now // story.frame_ms % 2

        step = elapsed % scene.ms // story.frame_ms
        mono = scene.frames[min(step, len(scene.frames) - 1)].convert("RGB")

        color = story.finished if now >= color_done else story.outline
        color = color.convert("RGB")
        if color_start <= now < color_done and flash:
            color = ImageOps.invert(color)

        image = Image.new("RGB", (2 * panel_width + 3 * margin,
                                  panel_height + 2 * margin + caption_height),
                          "dimgray")
        for x, panel in ((margin, mono), (panel_width + 2 * margin, color)):
            image.paste(ImageOps.scale(panel, zoom, Image.NEAREST),
                        (x, margin))
        ImageDraw.Draw(image).text(
            (margin, panel_height + margin + 8),
            f"{now / 1000:5.1f} s   {scene.name}", font=font, fill="white")
        yield image.quantize(16)


def save_preview(path, story):
    first, *rest = preview_frames(story)
    first.save(path, save_all=True, append_images=rest,
               duration=story.frame_ms, loop=0)


def parse_args():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("story", type=Path, help="story.json, next to its art")
    parser.add_argument("-o", "--output", type=Path, required=True,
                        help=".epds file for the board")
    parser.add_argument("--preview", type=Path,
                        help="also write a GIF of both panels")
    return parser.parse_args()


def main():
    args = parse_args()
    story = load_story(args.story)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(pack(story))
    if args.preview:
        save_preview(args.preview, story)


if __name__ == "__main__":
    try:
        main()
    except KeyError as error:
        sys.exit(f"story2epd: story.json has no {error}")
    except (OSError, TypeError, ValueError) as error:
        sys.exit(f"story2epd: {error}")
