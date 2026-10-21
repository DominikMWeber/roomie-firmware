"""Konvertierung der Klangdateien ins Format der Firmware: .raw, PCM s16le, mono, 16 kHz.

Kein Terminal-Code: convert_file() meldet seinen Fortschritt als Folge von Ereignissen,
die Oberflaeche zeichnet sie.
"""

import sys
from array import array

import av

AUDIO_EXTENSIONS = {".mp3", ".wav", ".flac", ".ogg", ".aac", ".m4a"}
# Dateinamen ohne Endung, in Reihenfolge der Funktionen (Schritt 3: DATEINAMEN); aus
# in.mp3 wird in.raw
SOUND_NAMES = ("in", "out", "startup", "reject", "notify")
# Hoechstlaenge in Sekunden je Klang (Spieldauern aus Schritt 1, 01_sounds.md); laengere
# Klaenge werden gekuerzt
MAX_SECONDS = {"in": 90, "out": 90, "startup": 3, "reject": 3, "notify": 10}
DEMO_FILES = ["in.mp3", "out.wav", "startup.ogg", "reject.flac", "notify.m4a"]

RATE = 16000                # Systemrate der Firmware
PEAK = 0.55                 # Spitzenpegel nach dem Normalisieren (Anteil von Vollaussteuerung)
FADE_SECONDS = 0.05         # Ausblenden am Schnitt, sonst knackt es
WRITE_CHUNK = 16384         # Bytes je Schreibschritt (Fortschritt beim Schreiben)


class ConvertError(Exception):
    """Datei nicht lesbar oder ohne Ton."""


def find_sound_files(folder):
    """{Name: Pfad} der umbenannten Klangdateien (Endung egal, Gross-/Kleinschreibung
    egal); fehlende Namen fehlen im Ergebnis."""
    found = {}
    for path in sorted(folder.iterdir()):
        name = path.stem.lower()
        if path.is_file() and path.suffix.lower() in AUDIO_EXTENSIONS and name in SOUND_NAMES:
            found.setdefault(name, path)
    return found


def convert_file(src, dst, max_seconds):
    """Wandelt src nach dst um. Liefert Ereignisse (phase, anteil, daten):
    phase "decode" (anteil 0..1 oder None, wenn die Laenge unbekannt ist), "trim",
    "normalize", "write" (anteil 0..1); daten = zuletzt erzeugte Bytes (fuer den Hexdump).
    Wirft ConvertError."""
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
                for out in resampler.resample(None):         # Rest aus dem Resampler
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
        samples.byteswap()                  # .raw ist little-endian
    data = samples.tobytes()
    with open(dst, "wb") as f:
        for start in range(0, len(data), WRITE_CHUNK):
            chunk = data[start:start + WRITE_CHUNK]
            f.write(chunk)
            yield "write", (start + len(chunk)) / len(data), chunk


def duration_seconds(container, stream):
    """Laenge in Sekunden laut Datei, None wenn unbekannt."""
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
    """Spitzenpegel auf peak * Vollaussteuerung (lauter oder leiser); Stille bleibt Stille."""
    loudest = max(max(samples), -min(samples))
    if loudest == 0:
        return
    gain = peak * 32767 / loudest
    samples[:] = array("h", (round(s * gain) for s in samples))
