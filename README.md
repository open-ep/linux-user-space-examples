# Linux user-space examples for PIXPAPER e-paper modules

C examples that drive Open-EP PIXPAPER panels from Linux user space over
spidev and libgpiod. No kernel driver is needed. Wiring and board setup are in
the board guides of each panel repo.

| Panel | Folder | Boards |
| ----- | ------ | ------ |
| [PIXPAPER-213-C](https://github.com/open-ep/PIXPAPER-213-C) (2.13", 4-colour) | [2.13/color/spi](2.13/color/spi) | FRDM-IMX93, i.MX8MP, Kakip, RK3588, TOPST D3-G, Raspberry Pi 2 |
| [PIXPAPER-213-M](https://github.com/open-ep/PIXPAPER-213-M) (2.13", mono) | [2.13/mono/spi](2.13/mono/spi) | FRDM-IMX93, Kakip, Milk-V Duo 256M, Raspberry Pi 5, TOPST D3-G |
| [PIXPAPER-426-M](https://github.com/open-ep/PIXPAPER-426-M) (4.26", mono) | [4.26/mono/spi](4.26/mono/spi) | FRDM-IMX93, Kakip, RK3588, TOPST D3-G |

Each folder has one `pixpaper-*-test-<board>.c` per board, plus a Python script
that converts a PNG into the header the test program draws.

Larger demos:

- [2.13/mono/spi/pet](2.13/mono/spi/pet) — virtual pet with partial refresh
- [2.13/mono/spi/video](2.13/mono/spi/video) — video playback on the 2.13" mono panel
- [2.13/dual/spi/story](2.13/dual/spi/story) — a story played across a mono and a 4-color 2.13" panel
- [4.26/mono/spi/video](4.26/mono/spi/video) — video playback on the 4.26" panel

`common/gpiod_compat.h` lets the same code build against libgpiod 1.x and 2.x.
`common/epd_spi.h` drives one or more panels on spidev from one process.
`common/header_pins.h` finds the GPIO line of a pin on the 40-pin header, with a
table per board in `common/boards/`.

Buy the modules at [open-ep.org](https://www.open-ep.org/shop.html?ref=gh-linux).
Questions: [open an issue](https://github.com/open-ep/linux-user-space-examples/issues)
or write to support@open-ep.org.

License: GPL-3.0 (see [LICENSE](LICENSE)).
