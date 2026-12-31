"""Run from any directory with MSVC (Developer Prompt) or g++ on PATH."""
import filecmp
from pathlib import Path
import shutil
import subprocess
import tempfile

host = Path(__file__).resolve().parent
root = host.parents[1]
with tempfile.TemporaryDirectory() as folder:
    work = Path(folder)
    current = root/"lib/TFTFireworks/src"
    app = root / "src"

    def check(name, sources, flags=(), arguments=()):
        if shutil.which("cl"):
            args = ["cl", "/nologo", "/std:c++17", "/O2", "/EHsc", "/utf-8", "/D_CRT_SECURE_NO_WARNINGS",
                    f"/I{current}", f"/I{host}", f"/I{app}", f"/Fe{name}.exe"]
            args += [f"/D{flag}" for flag in flags]
        else:
            args = ["g++", "-std=c++17", "-O2", f"-I{current}", f"-I{host}", f"-I{app}",
                    "-o", name + ".exe"]
            args += [f"-D{flag}" for flag in flags]
        subprocess.run(args + sources, cwd=work, check=True)
        subprocess.run([work/(name+".exe"), *arguments], cwd=work, check=True)

    check("shake", [host/"shake_check.cpp"])
    check("input", [host/"input_check.cpp", app/"services/InputManager.cpp"])
    for board, flags in [("tft", []), ("amoled", ["FW_AMOLED"]), ("embed", ["FW_T_EMBED_CC1101"]),
                         ("square", ["FW_AMOLED", "FW_WAVESHARE_216"])]:
        check("menu_" + board, [host/"menu_check.cpp", app/"app/Settings.cpp",
                                app/"ui/MenuController.cpp", current/"Fireworks.cpp"], flags)

    scene = [host/"check.cpp", current/"Fireworks.cpp"]
    check("tft", scene)
    for name, width, height, flags in [
        ("AMOLED", 536, 240, ["FW_AMOLED"]),
        ("Waveshare", 480, 480, ["FW_AMOLED", "FW_WAVESHARE_216"]),
    ]:
        tiled = work / f"{name}-tiles.bin"
        full = work / f"{name}-full.bin"
        check(name, scene, flags, [tiled.name])
        subprocess.run([work / f"{name}.exe", full.name, "all"], cwd=work, check=True)
        if full.stat().st_size != 720 * width * height * 2 or not filecmp.cmp(
                full, tiled, shallow=False):
            raise AssertionError(f"{name} tiled frames differ from full rectangles or are incomplete")
        print(f"720 {name} {width}x{height} tiled frames match full rectangles pixel for pixel")
