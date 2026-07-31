#!/usr/bin/env python3
"""Patch the embedded FW_VERSION_STRING version string in an already built
firmware .bin, for testing the SD-card OTA update flow without needing a
real new commit/tag for every test run.

Uses esptool's own image classes to load the app image, patch the version
bytes, and re-save it - which correctly recomputes the image's checksum
(and SHA-256 digest, if present) for us. Patching the raw file bytes
directly (an earlier version of this script did that) leaves the old
checksum in place, so esp_ota_end() rejects the candidate with "Checksum
failed" once flashed.

FW_VERSION_STRING is a compile-time macro, so it gets pasted into several
independently-compiled places in the binary - the searchable
FW_VERSION_MARKER_PREFIX marker in src/version.c, plus bare copies used by
various log calls and by fw_update_confirm_boot_ok()'s own version check.
Patching only the marker leaves those other copies showing the old version,
and makes confirm_boot_ok() permanently refuse to confirm the patched
image healthy (its "is this really the version I tried" check compares
against one of those unpatched copies). This script finds the marker to
learn the exact original version bytes, then replaces every occurrence of
those exact bytes anywhere in the image, keeping all copies consistent.

The replacement version must fit within the byte length of the version
string already embedded in the binary (see src/version.c: the marker array
is sized exactly to its original contents at compile time) - a shorter
replacement is padded with NUL bytes, a longer one is refused.

Usage:
    python patch_fw_version.py firmware.bin                     # inspect only
    python patch_fw_version.py firmware.bin v9.9.9              # write firmware-patched.bin
    python patch_fw_version.py firmware.bin v9.9.9 -o out.bin   # write out.bin
    python patch_fw_version.py firmware.bin v9.9.9 --in-place   # overwrite firmware.bin
"""

import argparse
import glob
import os
import sys

MARKER_PREFIX = b"@(#)FW_VERSION:"
DEFAULT_CHIP = "esp32s3"


def _import_esptool():
    try:
        import esptool  # noqa: F401

        return
    except ImportError:
        pass

    candidates = glob.glob(os.path.expanduser("~/.platformio/packages/tool-esptoolpy*"))
    for c in candidates:
        sys.path.insert(0, c)
        try:
            import esptool  # noqa: F401

            return
        except ImportError:
            sys.path.pop(0)

    sys.exit(
        "error: could not import esptool (checked pip-installed and "
        "~/.platformio/packages/tool-esptoolpy*). Install it or adjust "
        "the search path in this script."
    )


def find_marker(image) -> bytes:
    """Return the current_version bytes, read from the FW_VERSION_MARKER_PREFIX
    marker in src/version.c.

    The prefix string also appears on its own in fw_update.c (as
    FW_VERSION_MARKER_PREFIX, used for scanning candidates) - that copy is
    immediately followed by a NUL (no version), so it's distinguished from
    the real src/version.c marker by requiring at least one non-NUL byte
    right after the prefix.
    """
    candidates = []
    for seg in image.segments:
        data = seg.data
        pos = 0
        while True:
            start = data.find(MARKER_PREFIX, pos)
            if start == -1:
                break
            version_start = start + len(MARKER_PREFIX)
            if version_start < len(data) and data[version_start] != 0:
                candidates.append((data, version_start))
            pos = start + 1

    if not candidates:
        sys.exit(f"error: marker {MARKER_PREFIX!r} with a non-empty version not found.")
    if len(candidates) > 1:
        sys.exit(
            "error: found more than one marker with a non-empty version - "
            "refusing to guess which one to patch."
        )

    data, version_start = candidates[0]
    nul_pos = data.find(b"\x00", version_start)
    if nul_pos == -1:
        sys.exit("error: no NUL terminator found after marker - malformed segment?")

    return data[version_start:nul_pos]


def main() -> None:
    _import_esptool()
    from esptool.bin_image import LoadFirmwareImage

    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("bin_file", help="Path to the built firmware .bin")
    parser.add_argument(
        "new_version",
        nargs="?",
        help="Replacement version string (e.g. v9.9.9). Omit to just inspect.",
    )
    parser.add_argument("-o", "--output", help="Output path (default: <name>-patched.bin)")
    parser.add_argument(
        "--in-place",
        action="store_true",
        help="Overwrite bin_file instead of writing a new file",
    )
    parser.add_argument(
        "--chip", default=DEFAULT_CHIP, help=f"Target chip (default: {DEFAULT_CHIP})"
    )
    args = parser.parse_args()

    image = LoadFirmwareImage(args.chip, args.bin_file)

    # save() was written for the elf2image flow, where segments carry a
    # .name (e.g. to move ".flash.appdesc" to the front). Segments loaded
    # from an already-built .bin don't have one - they're already in valid
    # order, so this reorder step is a no-op for us; just satisfy the
    # attribute access.
    for seg in image.segments:
        if not hasattr(seg, "name"):
            seg.name = None

    current_version = find_marker(image)
    old_len = len(current_version)
    print(
        f"Current embedded version: {current_version.decode(errors='replace')!r} "
        f"({old_len} bytes)"
    )

    if args.new_version is None:
        return

    new_version_bytes = args.new_version.encode()
    if len(new_version_bytes) > old_len:
        sys.exit(
            f"error: new version {args.new_version!r} is {len(new_version_bytes)} bytes, "
            f"longer than the {old_len} bytes available in the binary. "
            "A same-length-or-shorter replacement is required - the marker array "
            "was sized at compile time and can't grow via binary patching."
        )

    padded = new_version_bytes + b"\x00" * (old_len - len(new_version_bytes))

    # Replace every occurrence of the exact original version bytes, not just
    # the one following the marker prefix - see module docstring. Same-length
    # replacement everywhere, so no segment needs resizing.
    total_replacements = 0
    for s in image.segments:
        count = s.data.count(current_version)
        if count:
            s.data = s.data.replace(current_version, padded)
            total_replacements += count
    print(f"Replaced {total_replacements} occurrence(s) of {current_version!r} in the image.")

    if args.in_place:
        out_path = args.bin_file
    elif args.output:
        out_path = args.output
    else:
        if args.bin_file.endswith(".bin"):
            out_path = args.bin_file[: -len(".bin")] + "-patched.bin"
        else:
            out_path = args.bin_file + "-patched"

    image.save(out_path)

    print(f"Patched version: {args.new_version!r} -> {out_path}")


if __name__ == "__main__":
    main()
