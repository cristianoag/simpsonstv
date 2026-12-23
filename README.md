# Simpsons TV

The TV from the Simpsons living room as a 3D-printed desk toy that really plays
videos. It holds an **ESP32-4848S040** (Guition-style 4-inch 480x480 capacitive
touch board, ESP32-S3).

| Front | Exploded |
| --- | --- |
| ![Front of the TV](hardware/preview/front.png) | ![Exploded view](hardware/preview/exploded.png) |

*Renders of the 3D model; the picture on the screen is only an illustration.*

## Features

- Printed TV with a CRT-shaped 4:3 window, knobs, speaker grille, legs and the
  antenna box with its zig-zag antennas, in separate parts for each colour.
- Plays videos from the microSD card, with sound.
- Touch the screen to pick a video or a **list file** that plays its videos in
  sequence.
- **Repeat** modes: off, the current video, or the whole selection.
- Pause, previous/next and volume on screen; settings are remembered.

## Parts

| Qty | Part |
| --- | --- |
| 1 | ESP32-4848S040 4-inch 480x480 capacitive touch board, with its stock back cover ([AliExpress](https://s.click.aliexpress.com/e/_c4pL25P8)) |
| 1 | 8 Ω 2 W speaker with 1.25 mm 2-pin plug, about 28 mm round ([AliExpress](https://s.click.aliexpress.com/e/_c4XmQ3GQ)) |
| 2 | M3 x 10 mm countersunk self-tapping screws ([AliExpress](https://s.click.aliexpress.com/e/_c4quCj0W)) |
| 1 | microSD card, FAT32 |
| | Filament in purple/lilac, dark blue and light blue; glue |

## Build it

1. **Print** the parts in [hardware/stl](hardware/stl). Print `coupon.stl` first
   to check that your board and cables fit. See the
   [printing and assembly guide](hardware/README.md).
2. **Flash** the ready-made firmware from the [firmware](firmware) folder: open
   [ESP Tool](https://espressif.github.io/esptool-js/) in Chrome or Edge,
   connect the board and program `simpsons-tv-full.bin` at address `0x0`.
   See the [quick steps](firmware/README.md). To build it yourself with
   [PlatformIO](https://platformio.org/) instead:

   ```powershell
   pio run -d software -t upload --upload-port COM3
   ```

3. **Convert** your videos on the PC (needs ffmpeg, or
   `pip install imageio-ffmpeg`):

   ```powershell
   python software\tools\convert.py C:\shows\season1 -o E:\season1 --list season1
   ```

4. Put the card in the TV, power it over USB-C and tap a video or a list.

More detail on controls, list files, video formats and troubleshooting is in the
[firmware guide](software/README.md).

## Folders

| Folder | Contents |
| --- | --- |
| [hardware](hardware) | OpenSCAD model, STL files, previews |
| [firmware](firmware) | Ready-to-flash binaries and flashing steps |
| [software](software) | ESP32 firmware (PlatformIO), video converter, tests |

## Status

The firmware compiles, its file and playlist logic is tested on the PC, and the
converter output was checked with the firmware's own parser. The STL files are
watertight and the assembled parts do not collide in the model. 

## Legal

A personal fan project, not for sale. *The Simpsons* and its designs belong to
their owners (20th Television / Disney); this project is not affiliated with or
endorsed by them. No videos are included: use only material you are entitled to.
