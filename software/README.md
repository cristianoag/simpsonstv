# Firmware

Arduino firmware for the ESP32-4848S040, built with PlatformIO.

## Flash

To flash without building, use the [ready-made firmware](../firmware/README.md).
To build from source:

```powershell
pio run -d software
pio run -d software -t upload --upload-port COM3
pio device monitor -p COM3 -b 115200
```

Replace `COM3` with your port. If flashing fails, hold BOOT, press RESET, then
release BOOT.

### Audio and relay boards

The audio pins (GPIO1, 2, 40) are shared with the relay outputs of some board
versions. For sound, the three 0 Ω links must be on **R21-R23** (boards sold for
relays have them on R25-R27). If your board still drives relays, connect nothing
to the relay terminals, or add `-DTV_AUDIO=0` to `build_flags` in
[platformio.ini](platformio.ini).

## Videos

The TV plays `.avi` files with **MJPEG video and PCM audio**. Other formats,
including MP4, must be converted on a PC first with
[tools/convert.py](tools/convert.py), which needs ffmpeg on `PATH` or
`pip install imageio-ffmpeg`:

```powershell
python software\tools\convert.py episode.mp4 -o E:\videos
python software\tools\convert.py C:\shows\season1 -o E:\season1 --list season1
```

| Option | Effect |
| --- | --- |
| `--preset full` (default) | 480x360, 15 fps, sharpest |
| `--preset smooth` | 240x180 doubled on screen, 24 fps; use if `full` stutters |
| `--preset slow-sd` | 240x180, 12 fps, 11 kHz audio, for cards that only work slowly |
| `--crop` | Fill the 4:3 window by cropping widescreen video, instead of black bars |
| `--volume 1.5` | Louder audio |
| `--list name` | Also write `name.m3u` with the converted files in order |

Settings shows the SD clock in use. At 1 MHz or less, use `slow-sd`; playback
may still stutter, so try another card.

## List files

A `.m3u`, `.m3u8`, `.txt` or `.lst` text file with one video per line. Lines
starting with `#` are ignored.

```text
# Sunday marathon
episode01.avi
season2/episode05.avi
/extras/intro.avi
```

Names are relative to the folder of the list; names starting with `/` start at
the top of the card. Missing files are skipped.

## Controls

- **Browser:** tap a folder, list or video. The button at the top right changes
  the repeat mode.
- **While playing:** tap the picture to show the controls: menu, previous,
  pause, next, repeat and volume. They hide after 5 seconds.
- **Settings:** repeat, volume, screen rotation, reload the SD card.

| Repeat | When a video ends |
| --- | --- |
| off | plays the next one in the list, then returns to the menu |
| one | plays the same video again |
| all | plays the next one, starting the list over after the last |

If the picture is upside down or sideways, use **Settings > Rotate screen**. The
default (180) is meant for the printed case, with the ports on the left.

## Serial commands

At 115200 baud: `ls [folder]`, `play /sdcard/file.avi`, `stop`, `pause`,
`next`, `prev`, `repeat`, `vol 0-10`, `rot`. Playback statistics (frames shown
and skipped) are printed every 5 seconds.

## Troubleshooting

| Symptom | Try |
| --- | --- |
| No SD card | FAT32 format; reinsert; unplug and replug USB |
| "Video is not MJPEG" | Convert the file with `convert.py` |
| Choppy picture, many skipped frames | `--preset smooth` |
| No sound | Volume, speaker on P7, the R21-R23 links |

## How it works

- A task on core 0 reads the AVI file into a few frame buffers and an audio
  buffer in PSRAM; a second task feeds the I2S amplifier.
- The main loop on core 1 decodes JPEG frames with
  [JPEGDEC](https://github.com/bitbank2/JPEGDEC) straight into the screen. Sound
  sets the pace: late frames are skipped.
- The SD card runs in SPI mode. The firmware tries 20 MHz first and steps down
  until reads are reliable.
- [lib/player](lib/player) has no Arduino dependencies and is tested on the PC:

  ```powershell
  python software\tools\test.py [converted.avi]
  ```

Board pin mapping and startup sequence follow the
[MSX Pocket](https://github.com/cristianoag/msx-pocket/blob/main/docs/hardware.md).
