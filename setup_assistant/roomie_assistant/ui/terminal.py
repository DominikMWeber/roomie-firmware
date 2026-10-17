"""Tastatur (ohne Blockieren, Windows + Linux/macOS) und Bildschirm."""

import os
import sys

from .theme import RESET

class Keyboard:
    def __enter__(self):
        if os.name == "nt":
            import msvcrt
            self._msvcrt = msvcrt
        else:
            import termios
            import tty
            self._termios = termios
            self._fd = sys.stdin.fileno()
            self._old = termios.tcgetattr(self._fd)
            tty.setcbreak(self._fd)
        return self

    def __exit__(self, *exc):
        if os.name != "nt":
            self._termios.tcsetattr(self._fd, self._termios.TCSADRAIN, self._old)

    def poll(self):
        """'enter', 'back', 'up', 'down', 'key' oder None, falls nichts gedrueckt wurde."""
        if os.name == "nt":
            if not self._msvcrt.kbhit():
                return None
            data = self._msvcrt.getwch()
            if data in ("\x00", "\xe0"):        # Pfeil-/Funktionstasten
                return {"H": "up", "P": "down"}.get(self._msvcrt.getwch(), "key")
        else:
            import select
            ready, _, _ = select.select([self._fd], [], [], 0)
            if not ready:
                return None
            data = os.read(self._fd, 1).decode(errors="ignore")
            if data == "\x1b":                  # Escape-Sequenz (Pfeiltasten usw.)
                seq = ""
                while len(seq) < 2 and select.select([self._fd], [], [], 0.01)[0]:
                    seq += os.read(self._fd, 1).decode(errors="ignore")
                if seq in ("[A", "OA"):
                    return "up"
                if seq in ("[B", "OB"):
                    return "down"
                # andere Sequenzen (F-Tasten usw.) verwerfen
                while select.select([self._fd], [], [], 0)[0]:
                    os.read(self._fd, 64)
                return "key"
        if data == "\x03":
            raise KeyboardInterrupt
        if data in ("\x08", "\x7f"):
            return "back"
        if data in ("\r", "\n", " "):
            return "enter"
        return "key"

    def flush(self):
        """Verwirft Tasten, die waehrend einer Animation gedrueckt wurden."""
        while self.poll():
            pass


class Screen:
    """Alternativer Bildschirmpuffer, Cursor aus; beim Beenden alles zurueck."""

    def __enter__(self):
        sys.stdout.write("\x1b[?1049h\x1b[?25l\x1b[2J")
        sys.stdout.flush()
        return self

    def __exit__(self, *exc):
        sys.stdout.write(RESET + "\x1b[2J\x1b[?25h\x1b[?1049l")
        sys.stdout.flush()


def enable_vt_mode():
    if os.name != "nt":
        return True
    import ctypes
    kernel32 = ctypes.windll.kernel32
    handle = kernel32.GetStdHandle(-11)
    mode = ctypes.c_uint32()
    if not kernel32.GetConsoleMode(handle, ctypes.byref(mode)):
        return False
    return bool(kernel32.SetConsoleMode(handle, mode.value | 0x0004))


def supports_truecolor():
    return os.name == "nt" or os.environ.get("COLORTERM", "") in ("truecolor", "24bit")
