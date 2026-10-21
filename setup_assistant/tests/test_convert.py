import math
import wave
from array import array

import av
import pytest

from roomie_assistant.steps.convert import (PEAK, RATE, SOUND_NAMES, ConvertError,
                                            convert_file, find_raw_files, find_sound_files)


def sine(seconds, rate, channels, amplitude=0.2):
    n = int(seconds * rate)
    return [amplitude * math.sin(2 * math.pi * 440 * i / rate) for i in range(n)], channels


def write_wav(path, seconds, rate=44100, channels=2):
    wave_data, _ = sine(seconds, rate, channels)
    pcm = array("h", (int(v * 32767) for v in wave_data for _ in range(channels)))
    with wave.open(str(path), "wb") as w:
        w.setnchannels(channels)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm.tobytes())


def write_encoded(path, codec, seconds, rate=44100):
    """Test file made with PyAV's encoders (mp3, aac, vorbis, opus, flac)."""
    with av.open(str(path), "w") as out:
        stream = out.add_stream(codec, rate=rate, layout="stereo")
        stream.codec_context.options = {"strict": "experimental"}   # FFmpeg's own Vorbis encoder
        fmt = stream.codec_context.format.name
        frame_size = stream.codec_context.frame_size or 1024
        values, _ = sine(seconds, rate, 2)
        pts = 0
        for start in range(0, len(values), frame_size):
            chunk = values[start:start + frame_size]
            frame = av.AudioFrame(format="fltp", layout="stereo", samples=len(chunk))
            for plane in frame.planes:
                plane.update(array("f", chunk).tobytes())
            frame.rate = rate
            frame.pts = pts
            pts += len(chunk)
            for resampled in av.AudioResampler(format=fmt, layout="stereo", rate=rate).resample(frame):
                out.mux(stream.encode(resampled))
        out.mux(stream.encode(None))


def run(src, dst, max_seconds):
    events = list(convert_file(src, dst, max_seconds))
    pcm = array("h", dst.read_bytes())
    return events, pcm


def test_wav_is_resampled_downmixed_and_normalized(tmp_path):
    src, dst = tmp_path / "out.wav", tmp_path / "out.raw"
    write_wav(src, 1.0)
    events, pcm = run(src, dst, 90)
    assert abs(len(pcm) - RATE) <= 32                   # 1 s at 16 kHz, mono
    assert max(map(abs, pcm)) == pytest.approx(PEAK * 32767, abs=2)
    decode = [p for phase, p, _ in events if phase == "decode"]
    assert decode == sorted(decode) and decode[-1] == pytest.approx(1, abs=0.01)
    assert [phase for phase, _, _ in events][-1] == "write"


def test_long_sound_is_trimmed_and_faded(tmp_path):
    src, dst = tmp_path / "startup.wav", tmp_path / "startup.raw"
    write_wav(src, 5.0)
    events, pcm = run(src, dst, 3)
    assert len(pcm) == 3 * RATE
    assert "trim" in [phase for phase, _, _ in events]
    assert pcm[-1] == 0                                 # faded out, no click


@pytest.mark.parametrize("codec, ext, rate", [
    ("libmp3lame", "mp3", 44100), ("aac", "m4a", 44100), ("aac", "aac", 44100),
    ("vorbis", "ogg", 44100), ("libopus", "ogg", 48000), ("flac", "flac", 44100)])
def test_compressed_formats(tmp_path, codec, ext, rate):
    src, dst = tmp_path / ("notify." + ext), tmp_path / "notify.raw"
    write_encoded(src, codec, 1.0, rate)
    _, pcm = run(src, dst, 10)
    assert abs(len(pcm) - RATE) < RATE * 0.1            # encoder priming/padding
    assert max(map(abs, pcm)) == pytest.approx(PEAK * 32767, abs=2)


def test_unreadable_file(tmp_path):
    src = tmp_path / "in.mp3"
    src.write_bytes(b"kein mp3" * 100)
    with pytest.raises(ConvertError):
        list(convert_file(src, tmp_path / "in.raw", 90))


def test_find_sound_files_by_name(tmp_path):
    for name in ("IN.MP3", "out.wav", "startup.ogg", "notes.txt", "reject.raw", "klingel.mp3"):
        (tmp_path / name).write_bytes(b"")
    found = find_sound_files(tmp_path)
    assert {k: p.name for k, p in found.items()} == \
        {"in": "IN.MP3", "out": "out.wav", "startup": "startup.ogg"}
    assert set(found) < set(SOUND_NAMES)


class FakeKeyboard:
    def poll(self):
        return None

    def flush(self):
        pass


def make_assistant(tmp_path, monkeypatch, frames):
    from roomie_assistant.i18n import Locale
    from roomie_assistant.ui.assistant import Assistant
    from roomie_assistant.ui.theme import MONO_THEME
    assistant = Assistant(FakeKeyboard(), MONO_THEME, 0, False, Locale("de"))
    assistant.folder = tmp_path
    assistant.REPLAY_SECONDS = 0.01
    monkeypatch.setattr(assistant, "draw",
                        lambda compose=None: frames.append(dict(assistant.conv or {})))
    return assistant


def test_assistant_converts_all_five(tmp_path, monkeypatch):
    for name, seconds in (("in", 1), ("out", 1), ("startup", 5), ("reject", 1), ("notify", 1)):
        write_wav(tmp_path / (name + ".wav"), seconds)
    frames = []
    assistant = make_assistant(tmp_path, monkeypatch, frames)
    assert assistant.convert_sounds() == "ok"
    assert sorted(p.name for p in tmp_path.glob("*.raw")) == \
        sorted(n + ".raw" for n in SOUND_NAMES)
    assert frames[-1]["progress"] == [100] * 5 and frames[-1]["failed"] is None
    phases = {f["phase"].split()[0] for f in frames if f.get("phase")}
    assert {"dekodiere", "kürze", "normalisiere", "schreibe"} <= phases


def test_assistant_skips_missing_files(tmp_path, monkeypatch):
    write_wav(tmp_path / "in.wav", 1)
    write_wav(tmp_path / "notify.wav", 1)
    frames = []
    assistant = make_assistant(tmp_path, monkeypatch, frames)
    assistant.SKIP_SECONDS = 0
    assert assistant.convert_sounds() == "partial"
    assert sorted(p.name for p in tmp_path.glob("*.raw")) == ["in.raw", "notify.raw"]
    assert frames[-1]["skipped"] == {1, 2, 3} and frames[-1]["failed"] is None
    assert "2/5" in frames[-1]["phase"]
    assert any("out.*" in f["phase"] for f in frames)


def test_assistant_fails_without_any_file(tmp_path, monkeypatch):
    frames = []
    assistant = make_assistant(tmp_path, monkeypatch, frames)
    assert assistant.convert_sounds() == "fail"
    assert not list(tmp_path.glob("*.raw"))


def test_find_raw_files(tmp_path):
    (tmp_path / "in.raw").write_bytes(b"\0\0")
    (tmp_path / "out.raw").write_bytes(b"")                  # empty: doesn't count
    (tmp_path / "startup.mp3").write_bytes(b"x")              # not converted
    assert {k: p.name for k, p in find_raw_files(tmp_path).items()} == {"in": "in.raw"}


@pytest.mark.parametrize("present, result", [(SOUND_NAMES, "ok"), (("in", "out"), "fail")])
def test_assistant_checks_the_raw_files(tmp_path, monkeypatch, present, result):
    for name in present:
        (tmp_path / (name + ".raw")).write_bytes(b"\0\0")
    frames = []
    assistant = make_assistant(tmp_path, monkeypatch, frames)
    assistant.CHECK_SECONDS = 0
    assert assistant.check_sounds() == result
    assert frames[-1]["skipped"] == {i for i, n in enumerate(SOUND_NAMES) if n not in present}

