"""Flashes the firmware onto a roomie over its native USB port (esptool).

No terminal code: flash() reports its progress through a callback, the UI draws it.
The firmware comes from the assistant's firmware/ folder: the images plus flash.json
(written by tools/package_firmware.py).
"""

import errno
import json
import os
from dataclasses import dataclass
from pathlib import Path

import serial
from esp_pylib.logger import EspLog
from esptool import cmds
from esptool.logger import TemplateLogger, log
from esptool.util import FatalError
from serial.tools import list_ports

MANIFEST = "flash.json"
CHIP = "esp32s3"
# USB vendor id of Espressif: the ESP32-S3's native USB port (USB-Serial/JTAG), both in the
# running firmware and in the ROM's download mode
ESPRESSIF_VID = 0x303A


class FlashError(Exception):
    """kind: "no_firmware", "permission", "busy" or "failed"; detail: esptool's message."""

    def __init__(self, kind, detail=""):
        super().__init__(detail or kind)
        self.kind = kind
        self.detail = detail


@dataclass
class Image:
    address: int
    path: Path


@dataclass
class Firmware:
    version: str
    images: list


def load_firmware(folder):
    """Reads folder/flash.json; raises FlashError("no_firmware") if it or an image is missing."""
    try:
        manifest = json.loads((folder / MANIFEST).read_text(encoding="utf-8"))
        images = [Image(int(img["address"], 16), folder / img["file"])
                  for img in manifest["images"]]
        version = manifest["version"]
    except (OSError, ValueError, KeyError, TypeError) as e:
        raise FlashError("no_firmware", str(e)) from e
    missing = [img.path.name for img in images if not img.path.is_file()]
    if missing or not images:
        raise FlashError("no_firmware", ", ".join(missing))
    return Firmware(version, images)


def find_ports():
    """Serial ports of connected ESP32-S3s (native USB), e.g. ["COM5"] or ["/dev/ttyACM0"]."""
    return sorted(p.device for p in list_ports.comports() if p.vid == ESPRESSIF_VID)


class _ProgressLogger(TemplateLogger):
    """Swallows esptool's console output and forwards its progress bars."""

    def __init__(self, on_progress):
        self.on_progress = on_progress

    def print(self, *args, **kwargs):
        pass

    def note(self, message):
        pass

    def warning(self, message):
        pass

    def error(self, message):
        pass

    def stage(self, finish=False):
        pass

    def progress_bar(self, cur_iter, total_iters, prefix="", suffix="", bar_length=30):
        if total_iters:
            self.on_progress(cur_iter / total_iters)

    def set_verbosity(self, verbosity):
        pass


def flash(port, firmware, on_event):
    """Writes all images to the roomie at port and restarts it. Calls
    on_event(phase, index, fraction) with phase "connect", "stub", "write" (index of the
    image, fraction 0..1) and "reset". Leaves nvs (WiFi credentials) untouched: only the
    images' own regions are written, no erase. Raises FlashError."""
    current = [None]
    # esptool's log is a proxy to a global logger; the installed one gets wrapped in an
    # adapter without set_logger(), so the previous logger is put back directly afterwards
    previous = EspLog.instance
    log.set_logger(_ProgressLogger(lambda frac: on_event("write", current[0], frac)))
    try:
        on_event("connect", None, None)
        with cmds.connect_esp(port=port, chip=CHIP) as esp:
            on_event("stub", None, None)
            esp = cmds.run_stub(esp)
            cmds.attach_flash(esp)
            for i, image in enumerate(firmware.images):
                current[0] = i
                on_event("write", i, 0.0)
                # skip_flashed: an unchanged region (e.g. the bootloader) is not rewritten
                cmds.write_flash(esp, [(image.address, str(image.path))], skip_flashed=True)
                on_event("write", i, 1.0)
            on_event("reset", None, None)
            cmds.reset_chip(esp, "hard-reset")
    except (FatalError, serial.SerialException, OSError) as e:
        raise FlashError(port_error_kind(e), str(e)) from e
    finally:
        EspLog.instance = previous


def port_error_kind(error):
    """"permission" (Linux: not in the dialout group), "busy" (another program has the
    port open) or "failed". esptool wraps port errors in a FatalError whose text always
    says "busy or doesn't exist", so this looks at the underlying OS error instead."""
    text = str(error)
    code = getattr(error, "errno", None)
    if code == errno.EBUSY or "Errno 16]" in text or "Device or resource busy" in text:
        return "busy"
    if code == errno.EACCES or "Errno 13]" in text or "Permission denied" in text \
            or "Access is denied" in text:
        # Windows has no port permissions: "Access is denied" means another program has it
        return "busy" if os.name == "nt" else "permission"
    return "failed"
