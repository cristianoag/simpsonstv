# Simpsons TV firmware

Ready-to-flash firmware for the ESP32-4848S040 board (ESP32-S3, 16 MB flash,
8 MB PSRAM). You do not need to build anything.

| File | Flash address | Use it for |
| --- | --- | --- |
| [simpsons-tv-full.bin](simpsons-tv-full.bin) | `0x0` | First install. Replaces whatever is on the board and clears saved settings. |
| [simpsons-tv-update.bin](simpsons-tv-update.bin) | `0x10000` | Updating a board that already runs Simpsons TV. Keeps settings. |

Built on 23 December 2026. SHA-256:

```text
45b24c99a7b7fb4dd1a45cca30de6824609f4f3d91ef5164eaa658ef108249b5  simpsons-tv-full.bin
0709296f028d95205058c9a104c6922640cd63269e067bded042f8061f686ed3  simpsons-tv-update.bin
```

This build has not been tried on a real board yet.

## Quick steps (browser)

1. **Audio check:** if your board still has relay outputs, connect nothing to
   the relay terminals. For sound, the 0 Ω links must be on R21-R23.
2. Connect the board to the PC with a USB **data** cable. It appears as a CH340
   serial port, such as `COM3`. If none appears, install the
   [CH340 driver](https://www.wch-ic.com/downloads/CH341SER_EXE.html).
3. Open [ESP Tool](https://espressif.github.io/esptool-js/) in Chrome or Edge,
   choose baud rate 921600, click **Connect** and pick that port. A board that
   runs MSX Pocket uses the same steps.
4. Set the flash address to `0x0`, choose `simpsons-tv-full.bin` and click
   **Program**.
5. Insert the FAT32 microSD card with your converted videos, then **unplug and
   replug USB**.

For an update, use address `0x10000` with `simpsons-tv-update.bin`, and do not
press **Erase all**.

## Command line instead

With Python 3, from the repository root:

```powershell
pip install esptool
python -m esptool --chip esp32s3 --port COM3 --baud 921600 write-flash 0x0 firmware\simpsons-tv-full.bin
```

For an update:

```powershell
python -m esptool --chip esp32s3 --port COM3 --baud 921600 write-flash 0x10000 firmware\simpsons-tv-update.bin
```

Replace `COM3` with your port.

## If it does not work

- **Cannot connect:** close any serial monitor. Hold BOOT, press RESET, release
  BOOT, then try again.
- **Transfer fails:** use baud rate 115200.
- **Picture upside down:** Settings > Rotate screen.
- **No SD card:** unplug and replug USB.

See the [firmware guide](../software/README.md) for converting videos and using
the TV.

## Refreshing these files

After changing the code, build and recreate both files (needs `esptool` 5 or
newer). `boot_app0.bin` comes from the PlatformIO packages folder.

```powershell
pio run -d software
$build = "software\.pio\build\esp32-4848s040"
python -m esptool --chip esp32s3 merge-bin -o firmware\simpsons-tv-full.bin `
  --flash-mode dio --flash-freq 80m --flash-size 16MB `
  0x0 $build\bootloader.bin 0x8000 $build\partitions.bin `
  0xe000 $HOME\.platformio\packages\framework-arduinoespressif32\tools\partitions\boot_app0.bin `
  0x10000 $build\firmware.bin
Copy-Item $build\firmware.bin firmware\simpsons-tv-update.bin
Get-FileHash firmware\*.bin
```

Then update the date and checksums above.
