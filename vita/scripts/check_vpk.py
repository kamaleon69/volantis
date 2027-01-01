#!/usr/bin/env python3
"""Smoke-test a Volantis VPK without needing a connected console.

Checks the executable, the LiveArea and the licence files.
Run after a real VitaSDK build; this does not exercise runtime streaming.
"""
import argparse
import sys
import zipfile
from pathlib import Path


REQUIRED_FILES = (
    "eboot.bin",
    "sce_sys/param.sfo",
    "sce_sys/icon0.png",
    "sce_sys/livearea/contents/template.xml",
    "sce_sys/livearea/contents/bg.png",
    "sce_sys/livearea/contents/startup.png",
    "assets/nerdfont.ttf",
    "LICENSE.txt",
    "CREDITOS.txt",
    "resources/xml/activity/main.xml",
    "resources/i18n/es/volantis.json",
    "resources/font/volantis-titulos.ttf",
)


def validate_vpk(path):
    """Return a list of descriptive failures (empty means packaging passes)."""
    path = Path(path)
    if not path.is_file():
        return [f"VPK does not exist: {path}"]

    errors = []
    try:
        with zipfile.ZipFile(path, "r") as archive:
            entries = archive.infolist()
            names = [entry.filename for entry in entries if not entry.is_dir()]
            duplicates = sorted({name for name in names if names.count(name) > 1})
            if duplicates:
                errors.append("Duplicate VPK entries: " + ", ".join(duplicates))

            for name in REQUIRED_FILES:
                if name not in names:
                    errors.append(f"Missing packaged file: {name}")
                elif archive.getinfo(name).file_size == 0:
                    errors.append(f"Empty packaged file: {name}")

            bad = archive.testzip()
            if bad is not None:
                errors.append(f"Corrupt VPK entry (CRC mismatch): {bad}")
    except (OSError, zipfile.BadZipFile, zipfile.LargeZipFile, EOFError) as error:
        errors.append(f"Unreadable VPK: {error}")
    return errors


def main(argv=None):
    parser = argparse.ArgumentParser(description="Verify the Volantis VPK")
    parser.add_argument("vpk", type=Path, help="path to the compiled moonlight.vpk")
    args = parser.parse_args(argv)

    problems = validate_vpk(args.vpk)
    if problems:
        for problem in problems:
            print(f"[VPK] ERROR: {problem}", file=sys.stderr)
        return 1
    print(f"[VPK] PASS: app, LiveArea, resources and licence in {args.vpk}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
