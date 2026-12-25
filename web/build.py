"""Bundle an existing cartridge and SameBoy. No network or ROM patching."""

import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
from zipfile import ZIP_DEFLATED, ZipFile

HERE = Path(__file__).resolve().parent
BUILD = HERE.parent / "build"
SITE = BUILD / "web"
ROM = BUILD / "PikaVolley.gb"


def compile_core(source, clang):
    # The browser replaces the host clock and has no rewind or debugger UI.
    # These are upstream feature switches, not changes to SameBoy's source.
    flags = [
        clang, "-O3", "-flto", "-std=gnu11", "-DNDEBUG", "-D_GNU_SOURCE",
        '-DGB_VERSION="1.0.5"', "-DGB_DISABLE_TIMEKEEPING", "-DGB_DISABLE_DEBUGGER",
        "-DGB_DISABLE_REWIND", "-DGB_DISABLE_CHEATS", "-DGB_DISABLE_CHEAT_SEARCH",
        "-Wno-multichar", "-I", source,
    ]
    omitted = {"rewind", "cheats", "cheat_search", "debugger", "sm83_disassembler", "symbol_hash"}
    core = [p for p in sorted((source / "Core").glob("*.c")) if p.stem not in omitted]
    adapter = BUILD / "web-core.o"
    subprocess.run([*flags, "-c", HERE / "core.c", "-o", adapter], check=True)
    subprocess.run([
        *flags, "-DGB_INTERNAL", "-mexec-model=reactor",
        "-Wl,--strip-all,--initial-memory=8388608,--max-memory=8388608",
        adapter, *core, "-o", SITE / "sameboy.wasm",
    ], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sameboy", type=Path, help="SameBoy 1.0.5 source with built boot ROMs")
    parser.add_argument("wasi_sdk", type=Path, help="Unpacked WASI SDK 35")
    args = parser.parse_args()
    source = args.sameboy.resolve()
    if (source / "version.mk").read_text().strip() != "VERSION := 1.0.5":
        parser.error("Use SameBoy v1.0.5 to match this adapter and its tests")
    if ROM.stat().st_size != 2 * 1024 * 1024:
        parser.error("Expected a 2 MiB PikaVolley.gb")

    SITE.mkdir(parents=True, exist_ok=True)
    compile_core(source, args.wasi_sdk.resolve() / "bin" / "clang")
    boot = source / "build" / "bin" / "BootROMs"
    files = {
        "index.html": HERE / "index.html",
        "player.js": HERE / "player.js",
        "player.css": HERE / "player.css",
        "sameboy.js": HERE / "sameboy.js",
        "dmg_boot.bin": boot / "dmg_boot.bin",
        "cgb_boot.bin": boot / "cgb_boot.bin",
        "SameBoy-LICENSE.txt": source / "LICENSE",
        "Fusion-Pixel-OFL.txt": HERE.parent / "tools" / "font" / "OFL.txt",
        ROM.name: ROM,
    }
    # Keep index.html at the ZIP root. Include only listed files even if
    # someone left test files in the local preview folder.
    archive = BUILD / "PikaVolley-web.zip"
    with ZipFile(archive, "w", ZIP_DEFLATED, compresslevel=9) as package:
        for name, path in files.items():
            shutil.copyfile(path, SITE / name)
        for name in sorted([*files, "sameboy.wasm"]):
            package.write(SITE / name, name)
    print(f"{archive.name} ({archive.stat().st_size:,} bytes)")
    print("ROM SHA-256", hashlib.sha256(ROM.read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
