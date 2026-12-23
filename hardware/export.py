"""Export every printable part to stl/ and render the preview images.

    python export.py [path to openscad]
"""

from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
SCAD = ROOT / "simpsons-tv.scad"
PARTS = ["body", "screen_frame", "knob", "grille", "back", "antenna_box", "box_window",
         "box_buttons", "antenna_left", "antenna_right", "antenna_balls", "legs", "coupon"]
# name: (part, camera as translate, rotate, distance)
VIEWS = {
    "front": ("assembly", "6,20,70,88,0,0,520"),
    "perspective": ("assembly", "6,20,70,78,0,28,520"),
    "rear": ("assembly", "6,20,70,75,0,215,520"),
    "exploded": ("exploded", "6,75,70,70,0,58,950"),
}


def main():
    openscad = sys.argv[1] if len(sys.argv) > 1 else (
        shutil.which("openscad") or r"C:\Program Files\OpenSCAD\openscad.com")
    if not Path(openscad).is_file():
        sys.exit("OpenSCAD not found; pass its path as the first argument")
    (ROOT / "stl").mkdir(exist_ok=True)
    (ROOT / "preview").mkdir(exist_ok=True)

    def run(args):
        result = subprocess.run([openscad, *args, str(SCAD)], capture_output=True, text=True)
        if result.returncode or "WARNING" in result.stderr:
            sys.exit(result.stderr)
        return result.stderr

    for part in PARTS:
        run(["-D", f'part="{part}"', "--export-format", "binstl", "-o",
             str(ROOT / "stl" / f"{part}.stl")])
        print("stl/" + part + ".stl")
    for name, (part, camera) in VIEWS.items():
        run(["-D", f'part="{part}"', f"--camera={camera}", "--imgsize=1200,1100",
             "--colorscheme=Tomorrow", "-o", str(ROOT / "preview" / f"{name}.png")])
        print("preview/" + name + ".png")


if __name__ == "__main__":
    main()
