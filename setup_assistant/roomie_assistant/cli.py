"""Kommandozeile und Start.

    uv run roomie-assistant [--tempo schnell|mittel|langsam]
                            [--farben grau|aus] [--kapitel 0-4] [--fehler]
    (ohne uv: python -m roomie_assistant ...)

Bedienung: ENTER = weiter, RUECKTASTE = eine Seite zurueck, STRG+C = beenden.
"""

import argparse
import os
import sys
import traceback

from .i18n import Locale
from .ui.assistant import Assistant
from .ui.terminal import Keyboard, Screen, enable_vt_mode, supports_truecolor
from .ui.theme import MONO_THEME, make_grey_theme

TEMPO = {"schnell": 0.008, "mittel": 0.022, "langsam": 0.045}


def main():
    locale = Locale()
    t = locale.ui
    parser = argparse.ArgumentParser(prog="roomie-assistant", description=t("cli.description"))
    parser.add_argument("--tempo", choices=TEMPO, default="mittel",
                        help=t("cli.tempo_help"))
    parser.add_argument("--farben", choices=("grau", "aus"),
                        default="aus" if os.environ.get("NO_COLOR") else "grau",
                        help=t("cli.farben_help"))
    parser.add_argument("--kapitel", type=int, choices=range(len(locale.step_titles) + 1),
                        default=0,
                        help=t("cli.kapitel_help"))
    parser.add_argument("--fehler", action="store_true",
                        help=t("cli.fehler_help"))
    args = parser.parse_args()

    if not (sys.stdin.isatty() and sys.stdout.isatty()):
        print(t("cli.not_a_tty"))
        return 1
    if not enable_vt_mode():
        print(t("cli.no_vt"))
        return 1

    theme = make_grey_theme(supports_truecolor()) if args.farben == "grau" else MONO_THEME
    try:
        with Keyboard() as kb, Screen():
            Assistant(kb, theme, TEMPO[args.tempo], args.fehler, locale).run(args.kapitel)
    except KeyboardInterrupt:
        print(t("cli.goodbye"))
        return 130
    return 0


def run():
    """Einstiegspunkt (`roomie-assistant` bzw. `python -m roomie_assistant`)."""
    try:
        sys.exit(main())
    except Exception:
        traceback.print_exc()
        if os.name == "nt":             # per Doppelklick gestartet: Fenster offen lassen
            input("\nDrücke ENTER zum Beenden.")
        sys.exit(1)
