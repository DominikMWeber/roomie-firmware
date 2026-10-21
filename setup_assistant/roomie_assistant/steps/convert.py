"""Converts the sound files to the firmware's format: .raw, PCM s16le, mono, 16 kHz.

No terminal code: convert_file() reports its progress as a sequence of events, and the
UI draws them.
"""

import sys
from array import array

import av

AUDIO_EXTENSIONS = {".mp3", ".wav", ".flac", ".ogg", ".aac", ".m4a"}
# File names without extension, in order of their function (step 3: DATEINAMEN);
# in.mp3 becomes in.raw
SOUND_NAMES = ("in", "out", "startup", "reject", "notify")
# Maximum length in seconds per sound (playing times from step 1, 01_sounds.md); longer
# sounds are trimmed
MAX_SECONDS = {"in": 90, "out": 90, "startup": 3, "reject": 3, "notify": 10}
DEMO_FILES = ["in.mp3", "out.wav", "startup.ogg", "reject.flac", "notify.m4a"]

RATE = 16000                # the firmware's system rate
PEAK = 0.55                 # peak level after normalizing (fraction of full scale)
FADE_SECONDS = 0.05         # fade out at the cut, otherwise it clicks
WRITE_CHUNK = 16384         # bytes per write step (progress while writing)


class ConvertError(Exception):
    """File unreadable or without audio."""


def find_sound_files(folder):
    """{name: path} of the renamed sound files (any extension, case-insensitive);
    missing names are left out."""
    found = {}
    for path in sorted(folder.iterdir()):
        name = path.stem.lower()
        if path.is_file() and path.suffix.lower() in AUDIO_EXTENSIONS and name in SOUND_NAMES:
            found.setdefault(name, path)
    return found


def find_raw_files(folder):
    """{name: path} of the converted files (in.raw etc.) that exist and aren't empty."""
    found = {}
    for name in SOUND_NAMES:
        path = folder / (name + ".raw")
        if path.is_file() and path.stat().st_size > 0:
            found[name] = path
    return found


def convert_file(src, dst, max_seconds):
    """Converts src to dst. Yields events (phase, fraction, data):
    phase "decode" (fraction 0..1, or None if the length is unknown), "trim",
    "normalize", "write" (fraction 0..1); data = the bytes just produced (for the hex dump).
    Raises ConvertError."""
    max_samples = int(max_seconds * RATE)
    samples = array("h")
    try:
        with av.open(str(src)) as container:
            stream = next((s for s in container.streams if s.type == "audio"), None)
            if stream is None:
                raise ConvertError("keine Tonspur")
            length = duration_seconds(container, stream)
            total = min(length, max_seconds) if length else None
            resampler = av.AudioResampler(format="s16", layout="mono", rate=RATE)
            for frame in container.decode(stream):
                for out in resampler.resample(frame):
                    data = bytes(out.planes[0])[:out.samples * 2]
                    samples.frombytes(data)
                    yield "decode", progress(len(samples), total), data
                if len(samples) >= max_samples:
                    break
            else:
                for out in resampler.resample(None):         # flush the resampler
                    samples.frombytes(bytes(out.planes[0])[:out.samples * 2])
    except av.FFmpegError as e:
        raise ConvertError(str(e)) from e
    if not samples:
        raise ConvertError("keine Tonspur")

    if len(samples) > max_samples:
        yield "trim", None, b""
        del samples[max_samples:]
        fade_out(samples, int(FADE_SECONDS * RATE))
    yield "normalize", None, b""
    normalize(samples, PEAK)

    if sys.byteorder == "big":
        samples.byteswap()                  # .raw is little-endian
    data = samples.tobytes()
    with open(dst, "wb") as f:
        for start in range(0, len(data), WRITE_CHUNK):
            chunk = data[start:start + WRITE_CHUNK]
            f.write(chunk)
            yield "write", (start + len(chunk)) / len(data), chunk


def duration_seconds(container, stream):
    """Length in seconds according to the file, None if unknown."""
    if stream.duration and stream.time_base:
        return float(stream.duration * stream.time_base)
    if container.duration:
        return container.duration / av.time_base
    return None


def progress(n_samples, total_seconds):
    if not total_seconds:
        return None
    return min(1.0, n_samples / (total_seconds * RATE))


def fade_out(samples, n):
    n = min(n, len(samples))
    for k in range(n):
        i = len(samples) - n + k
        samples[i] = int(samples[i] * (n - 1 - k) / n)


def normalize(samples, peak):
    """Scales the peak to peak * full scale (louder or quieter); silence stays silent."""
    loudest = max(max(samples), -min(samples))
    if loudest == 0:
        return
    gain = peak * 32767 / loudest
    samples[:] = array("h", (round(s * gain) for s in samples))
