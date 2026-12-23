"""Build and run the host tests. Pass an .avi path to check a converted video too."""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
compiler = shutil.which("g++") or shutil.which("clang++")
if not compiler:
    sys.exit("Install g++ or clang++ to run the tests")
# MSYS2 compilers fail silently unless their DLLs are on PATH.
os.environ["PATH"] = str(Path(compiler).parent) + os.pathsep + os.environ["PATH"]

with tempfile.TemporaryDirectory() as folder:
    binary = str(Path(folder) / "test.exe")
    sources = [ROOT / "test" / "test.cpp", ROOT / "lib" / "player" / "avi.cpp",
               ROOT / "lib" / "player" / "playlist.cpp"]
    subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-o", binary,
                    *map(str, sources)], check=True)
    sys.exit(subprocess.run([binary, *sys.argv[1:]]).returncode)
