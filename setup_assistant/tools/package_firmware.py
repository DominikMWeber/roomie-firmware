"""Copies a PlatformIO build into the assistant's firmware/ folder and writes flash.json.

    uv run python tools/package_firmware.py ../.pio/build/roomie firmware

The version comes from the FW_VERSION marker inside firmware.bin (include/version.h), the
same one the SD-card updater reads. Development builds (-N-gHASH, -dirty) are refused
unless --allow-dev is given; CI must only package clean tags.
"""

import argparse
import json
import re
import shutil
import sys
from pathlib import Path

# Flash addresses of the four images (ESP32-S3; partitions.csv: otadata at 0xe000, app0 at
# 0x10000). nvs at 0x9000 lies in between and is never written, so WiFi credentials survive.
IMAGES = [(0x0, "bootloader.bin"), (0x8000, "partitions.bin"),
          (0xe000, "ota_data_initial.bin"), (0x10000, "firmware.bin")]
MARKER = rb"@\(#\)FW_VERSION:([^\x00]+)"
CLEAN_TAG = re.compile(r"^v\d+\.\d+\.\d+$")


def firmware_version(app):
    m = re.search(MARKER, app.read_bytes())
    if not m:
        sys.exit("%s: no FW_VERSION marker found" % app)
    return m.group(1).decode("ascii")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("build_dir", type=Path, help="PlatformIO build folder, e.g. .pio/build/roomie")
    parser.add_argument("out_dir", type=Path, help="target folder, e.g. firmware")
    parser.add_argument("--allow-dev", action="store_true",
                        help="also package development builds (not for releases)")
    args = parser.parse_args()

    missing = [name for _, name in IMAGES if not (args.build_dir / name).is_file()]
    if missing:
        sys.exit("missing in %s: %s" % (args.build_dir, ", ".join(missing)))
    version = firmware_version(args.build_dir / "firmware.bin")
    if not CLEAN_TAG.match(version) and not args.allow_dev:
        sys.exit("refusing development build %s (use --allow-dev for testing)" % version)

    args.out_dir.mkdir(parents=True, exist_ok=True)
    for _, name in IMAGES:
        shutil.copyfile(args.build_dir / name, args.out_dir / name)
    manifest = {"version": version, "chip": "esp32s3",
                "images": [{"address": "0x%x" % addr, "file": name} for addr, name in IMAGES]}
    (args.out_dir / "flash.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print("packaged firmware %s -> %s" % (version, args.out_dir))


if __name__ == "__main__":
    main()
