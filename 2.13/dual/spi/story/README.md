# Dual-panel story

A short story on two 2.13" PixPaper panels side by side, mono on the left and
4-color on the right. A little man throws his bucket of paint off the edge of
the mono panel. The outline on the color panel starts to refresh, he waits,
falls asleep, gets scared by the flashing and jumps after it. When the color
picture is done he is in it, and only his footprints and a shoe are left on
the mono panel.

## Layout

| File | Description |
|---|---|
| `art/*.gif` | The mono panel, one GIF per scene |
| `art/outline.png`, `art/finished.png` | The color panel before and after its refresh |
| `art/story.json` | The order of the scenes, and where the color refresh starts and ends |
| `story2epd.py` | Converts `art/` into `story.epds` for the board |
| `pixpaper-213-dual-test-kakip-story.c` | Wiring on Kakip |
| `story_app.h`, `player.h`, `story.h` | Options, playback, `.epds` file and schedule |

The panel drivers and their defaults are shared: `common/2.13/mono.h` and
`common/2.13/color.h`, on top of `common/epd_spi.h`.

## Wiring on Kakip

Both panels share DIN (pin 19) and CLK (pin 23).

![Kakip 40-pin header with both panels: DIN on pin 19 and CLK on pin 23 are shared, the mono panel has CS on pin 24, the 4-color panel has CS on pin 26](images/wiring-kakip.svg)

| Signal | Mono (`/dev/spidev1.0`) | 4-color (`/dev/spidev1.1`) |
|---|---|---|
| VCC (3.3 V) | pin 1 | pin 17 |
| GND | pin 9 | pin 20 |
| CS | pin 24 | pin 26 |
| DC | pin 29 | pin 15 |
| RST | pin 31 | pin 16 |
| BUSY | pin 37 | pin 18 |

Other wiring needs no rebuild, for example `--mono-pins 11,13,22`.

The pins that are free to use are in `common/boards/kakip.h`. For another board
add such a file, copy the Kakip `.c` file, change the values and add its name,
without `.c`, to `BOARDS` in the `Makefile`.

## Build

On the host, with Python 3 and Pillow:

```sh
make build/story.epds
make preview            # the .epds file and build/story.gif
```

On the board, with the libgpiod headers (1.x or 2.x):

```sh
make
```

## Run

```sh
sudo ./pixpaper-213-dual-test-kakip-story build/story.epds
sudo ./pixpaper-213-dual-test-kakip-story --loop build/story.epds   # until Ctrl-C
```

## Make your own story

Draw the scenes in any program that saves GIFs, 250x122 in black and white.
The frame times of the GIF are kept, in steps of `frame_ms`. Draw two 250x122
PNGs in black, white, yellow and red for the color panel. Then list them in
`art/story.json`:

| Key | Meaning |
|---|---|
| `"gif"` | The file of the scene |
| `"cue": "color_refresh"` | The color refresh starts when this scene ends |
| `"cue": "color_done"` | The color refresh is done when this scene ends |
| `"stretch": true` | Repeat this scene for as long as the color refresh needs |
| `"full_refresh": true` | Start this scene with a full refresh, which clears the ghosting |

`color_refresh`, `stretch` and `color_done` are needed once each, in this
order. The scenes between the two cues must fit into `color_refresh_ms`.

## Timing

Before each run the player draws the outline and measures how long that
refresh takes. The scene marked `stretch` is repeated to fill that time, so the
footprints appear when the color picture is done.

Partial frames leave some ghosting. The first frame of each scene therefore
drives every pixel instead of the changed ones, without a flash. `--clean N`
sets for how long, `--clean 0` turns it off.

Measured on Kakip at 5 MHz: color refresh 19.4 s, mono partial frame 182 ms,
mono full refresh 2.7 s.
