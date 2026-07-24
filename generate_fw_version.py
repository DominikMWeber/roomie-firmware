#!/usr/bin/env python3
"""
Build script to generate the firmware version header from git.
Runs `git describe` and writes include/generated/fw_version.h.
"""

import os
import subprocess


def generate_fw_version():
    """Write FW_VERSION_STRING header from `git describe`"""
    output_file = "include/generated/fw_version.h"

    try:
        version = subprocess.check_output(
            ["git", "describe", "--tags", "--always", "--dirty"],
            stderr=subprocess.STDOUT,
        ).decode().strip()
    except (subprocess.CalledProcessError, FileNotFoundError) as e:
        print(f"Warning: git describe failed ({e}), using 'unknown'")
        version = "unknown"

    header_content = f"""// Auto-generated file - DO NOT EDIT
// Generated from `git describe --tags --always --dirty`

#ifndef __FW_VERSION_H__
#define __FW_VERSION_H__

#define FW_VERSION_STRING "{version}"

#endif // __FW_VERSION_H__
"""

    os.makedirs(os.path.dirname(output_file), exist_ok=True)

    with open(output_file, "w", encoding="utf-8") as f:
        f.write(header_content)

    print(f"✓ FW version: {version} -> {output_file}")


generate_fw_version()
