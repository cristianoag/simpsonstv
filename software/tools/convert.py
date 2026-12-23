"""Convert videos to the AVI (MJPEG + PCM) format the Simpsons TV plays.

Needs ffmpeg on PATH, or `pip install imageio-ffmpeg`.

    python convert.py episode.mp4 -o D:\\videos
    python convert.py C:\\shows\\season1 -o D:\\season1 --list season1
"""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

# width, height, frames per second, JPEG quality (lower is better), audio Hz
PRESETS = {
    "full": (480, 360, 15, 9, 22050),
    "smooth": (240, 180, 24, 6, 22050),
    "slow-sd": (240, 180, 12, 10, 11025),
}
VIDEO_TYPES = {".mp4", ".mkv", ".avi", ".mov", ".m4v", ".webm", ".wmv", ".mpg", ".mpeg", ".ts",
               ".flv", ".gif"}


def find_ffmpeg():
    found = shutil.which("ffmpeg")
    if found:
        return found
    try:
        import imageio_ffmpeg
    except ImportError:
        sys.exit("ffmpeg not found: install it or run `pip install imageio-ffmpeg`")
    return imageio_ffmpeg.get_ffmpeg_exe()


def command(ffmpeg, source, target, preset, crop=False, volume=1.0):
    width, height, fps, quality, rate = PRESETS[preset]
    if crop:
        fit = (f"scale={width}:{height}:force_original_aspect_ratio=increase:flags=lanczos,"
               f"crop={width}:{height}")
    else:
        fit = (f"scale={width}:{height}:force_original_aspect_ratio=decrease:flags=lanczos,"
               f"pad={width}:{height}:(ow-iw)/2:(oh-ih)/2")
    # Square the pixels first so anamorphic sources keep their shape.
    filters = f"scale=trunc(iw*sar/2)*2:ih,setsar=1,{fit},fps={fps}"
    return [ffmpeg, "-hide_banner", "-loglevel", "error", "-stats", "-y", "-i", str(source),
            "-map", "0:v:0", "-map", "0:a:0?", "-sn", "-dn",
            "-vf", filters, "-c:v", "mjpeg", "-pix_fmt", "yuvj420p", "-q:v", str(quality),
            "-vtag", "MJPG",
            "-af", f"volume={volume}", "-c:a", "pcm_u8", "-ar", str(rate), "-ac", "1",
            "-f", "avi", str(target)]


def natural(path):
    parts, number = [], ""
    for char in path.name.lower() + "\0":
        if char.isdigit():
            number += char
            continue
        if number:
            parts.append((0, int(number), ""))
            number = ""
        parts.append((1, 0, char))
    return parts


def sources(inputs):
    for item in map(Path, inputs):
        if item.is_dir():
            yield from sorted((f for f in item.iterdir() if f.suffix.lower() in VIDEO_TYPES),
                              key=natural)
        elif item.is_file():
            yield item
        else:
            sys.exit(f"Not found: {item}")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("inputs", nargs="+", help="video files or folders")
    parser.add_argument("-o", "--output", default="converted", help="output folder")
    parser.add_argument("--preset", choices=PRESETS, default="full")
    parser.add_argument("--crop", action="store_true",
                        help="fill the 4:3 screen by cropping instead of adding black bars")
    parser.add_argument("--volume", type=float, default=1.0, help="audio gain, e.g. 1.5")
    parser.add_argument("--list", help="also write a playlist with this name")
    args = parser.parse_args()

    output = Path(args.output)
    output.mkdir(parents=True, exist_ok=True)
    ffmpeg = find_ffmpeg()
    done, failed = [], []
    for source in sources(args.inputs):
        target = output / (source.stem + ".avi")
        if os.path.abspath(target) == os.path.abspath(source):
            sys.exit(f"Choose another output folder: {source} would be overwritten")
        if target.name in done:
            target = output / f"{source.stem}_{source.suffix[1:]}.avi"
        print(f"{source.name} -> {target}")
        result = subprocess.run(command(ffmpeg, source, target, args.preset, args.crop,
                                        args.volume))
        if result.returncode:
            failed.append(source.name)
            target.unlink(missing_ok=True)
        else:
            done.append(target.name)

    if args.list and done:
        playlist = output / f"{Path(args.list).stem}.m3u"
        playlist.write_text("#EXTM3U\n" + "\n".join(done) + "\n", encoding="utf-8")
        print(f"Playlist: {playlist}")
    if failed:
        sys.exit("Failed: " + ", ".join(failed))
    if not done:
        sys.exit("No videos found")


if __name__ == "__main__":
    main()
