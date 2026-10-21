import json
from types import SimpleNamespace

import pytest
import serial
from esptool.logger import log
from esptool.util import FatalError

from roomie_assistant.steps import flash as flash_mod
from roomie_assistant.steps.flash import (FlashError, find_ports, flash, load_firmware,
                                          port_error_kind)

IMAGES = [("0x0", "bootloader.bin"), ("0x8000", "partitions.bin"),
          ("0xe000", "ota_data_initial.bin"), ("0x10000", "firmware.bin")]


def make_firmware(folder, version="v0.4.0"):
    folder.mkdir(exist_ok=True)
    for _, name in IMAGES:
        (folder / name).write_bytes(b"\xff" * 64)
    manifest = {"version": version, "chip": "esp32s3",
                "images": [{"address": a, "file": f} for a, f in IMAGES]}
    (folder / "flash.json").write_text(json.dumps(manifest))
    return folder


def test_load_firmware(tmp_path):
    fw = load_firmware(make_firmware(tmp_path / "firmware"))
    assert fw.version == "v0.4.0"
    assert [(i.address, i.path.name) for i in fw.images] == \
        [(0x0, "bootloader.bin"), (0x8000, "partitions.bin"),
         (0xe000, "ota_data_initial.bin"), (0x10000, "firmware.bin")]


@pytest.mark.parametrize("damage", ["no_manifest", "missing_image", "bad_json"])
def test_load_firmware_errors(tmp_path, damage):
    folder = make_firmware(tmp_path / "firmware")
    if damage == "no_manifest":
        (folder / "flash.json").unlink()
    elif damage == "missing_image":
        (folder / "firmware.bin").unlink()
    else:
        (folder / "flash.json").write_text("{")
    with pytest.raises(FlashError) as e:
        load_firmware(folder)
    assert e.value.kind == "no_firmware"


def test_find_ports_only_espressif(monkeypatch):
    ports = [SimpleNamespace(device="/dev/ttyACM1", vid=0x303A),
             SimpleNamespace(device="/dev/ttyUSB0", vid=0x10C4),       # CP210x bridge
             SimpleNamespace(device="/dev/ttyS0", vid=None)]
    monkeypatch.setattr(flash_mod.list_ports, "comports", lambda: ports)
    assert find_ports() == ["/dev/ttyACM1"]


class FakeEsp:
    def __enter__(self):
        return self

    def __exit__(self, *exc):
        return False


def fake_esptool(monkeypatch, calls, fail_at=None):
    def connect_esp(port, chip):
        calls.append(("connect", port, chip))
        if fail_at == "connect":
            raise FatalError("Failed to connect to ESP32-S3: No serial data received.")
        return FakeEsp()

    def write_flash(esp, addr_data, **kwargs):
        calls.append(("write", addr_data[0][0], kwargs))
        for k in range(1, 5):
            log.progress_bar(k, 4)                  # esptool reports through the logger

    monkeypatch.setattr(flash_mod.cmds, "connect_esp", connect_esp)
    monkeypatch.setattr(flash_mod.cmds, "run_stub", lambda esp: esp)
    monkeypatch.setattr(flash_mod.cmds, "attach_flash", lambda esp: None)
    monkeypatch.setattr(flash_mod.cmds, "write_flash", write_flash)
    monkeypatch.setattr(flash_mod.cmds, "reset_chip",
                        lambda esp, mode: calls.append(("reset", mode)))


def test_flash_writes_each_image_and_reports_progress(tmp_path, monkeypatch):
    calls, events = [], []
    fake_esptool(monkeypatch, calls)
    fw = load_firmware(make_firmware(tmp_path / "firmware"))
    flash("/dev/ttyACM0", fw, lambda *e: events.append(e))
    assert calls[0] == ("connect", "/dev/ttyACM0", "esp32s3")
    writes = [c for c in calls if c[0] == "write"]
    assert [w[1] for w in writes] == [0x0, 0x8000, 0xe000, 0x10000]     # no erase, no merge
    assert all(w[2] == {"skip_flashed": True} for w in writes)
    assert calls[-1] == ("reset", "hard-reset")
    progress = [(i, f) for phase, i, f in events if phase == "write"]
    assert (3, 0.5) in progress and progress[-1] == (3, 1.0)
    assert [e[0] for e in events if e[0] != "write"] == ["connect", "stub", "reset"]


def test_flash_connection_error(tmp_path, monkeypatch):
    calls = []
    fake_esptool(monkeypatch, calls, fail_at="connect")
    fw = load_firmware(make_firmware(tmp_path / "firmware"))
    with pytest.raises(FlashError) as e:
        flash("/dev/ttyACM0", fw, lambda *e: None)
    assert e.value.kind == "failed" and "No serial data" in e.value.detail


@pytest.mark.parametrize("error, os_name, kind", [
    (serial.SerialException(13, "Permission denied"), "posix", "permission"),
    (FatalError("Could not open /dev/ttyACM0, the port is busy or doesn't exist.\n"
                "([Errno 13] could not open port: Permission denied)"), "posix", "permission"),
    (FatalError("Could not open COM5, the port is busy or doesn't exist.\n"
                "(could not open port 'COM5': PermissionError(13, 'Access is denied.'))"),
     "nt", "busy"),
    (FatalError("Could not open /dev/ttyACM0, the port is busy or doesn't exist.\n"
                "([Errno 16] Device or resource busy)"), "posix", "busy"),
    (FatalError("Could not open /dev/ttyACM9, the port is busy or doesn't exist.\n"
                "([Errno 2] No such file or directory)"), "posix", "failed"),
])
def test_port_error_kind(monkeypatch, error, os_name, kind):
    monkeypatch.setattr(flash_mod.os, "name", os_name)
    assert port_error_kind(error) == kind


class FakeKeyboard:
    def poll(self):
        return None

    def flush(self):
        pass


def make_assistant(tmp_path, monkeypatch, frames):
    from roomie_assistant.i18n import Locale
    from roomie_assistant.ui import assistant as assistant_mod
    from roomie_assistant.ui.theme import MONO_THEME
    assistant = assistant_mod.Assistant(FakeKeyboard(), MONO_THEME, 0, False, Locale("de"))
    assistant.folder = tmp_path
    assistant.PORT_WAIT_SECONDS = 0
    monkeypatch.setattr(assistant, "draw",
                        lambda compose=None: frames.append(dict(assistant.conv or {})))
    return assistant, assistant_mod


def test_assistant_flashes(tmp_path, monkeypatch):
    make_firmware(tmp_path / "firmware")
    frames = []
    assistant, mod = make_assistant(tmp_path, monkeypatch, frames)
    monkeypatch.setattr(mod, "find_ports", lambda: ["COM5"])
    fake_esptool(monkeypatch, [])
    assert assistant.flash_firmware() == "ok"
    assert frames[-1]["progress"] == [100] * 4
    assert "v0.4.0" in frames[-1]["phase"] and "COM5" in frames[-1]["hexline"]


@pytest.mark.parametrize("setup, phase", [("no_firmware", "keine Firmware"),
                                          ("no_device", "kein roomie")])
def test_assistant_flash_failures(tmp_path, monkeypatch, setup, phase):
    if setup == "no_device":
        make_firmware(tmp_path / "firmware")
    frames = []
    assistant, mod = make_assistant(tmp_path, monkeypatch, frames)
    monkeypatch.setattr(mod, "find_ports", lambda: [])
    assert assistant.flash_firmware() == "fail"
    assert phase in frames[-1]["phase"]
