"""Kommandozeile und Start.

    uv run roomie-assistant [--lang de|en] [--speed fast|medium|slow]
                            [--colors grey|off] [--size auto|small|large]
                            [--chapter N] [--simulate-failure]
    (ohne uv: python -m roomie_assistant ...)

Bedienung: ENTER = weiter, RUECKTASTE = eine Seite zurueck, STRG+C = beenden.
"""

import argparse
import os
import shutil
import sys
import traceback

from . import i18n
from .i18n import Locale
from .ui import layout
from .ui.assistant import Assistant
from .ui.terminal import Keyboard, Screen, enable_vt_mode, supports_truecolor
from .ui.theme import MONO_THEME, make_grey_theme

SPEED = {"fast": 0.008, "medium": 0.022, "slow": 0.045}

# Vor dem Laden der Sprachdateien (die selbst fehlschlagen koennen) zweisprachig
crash_prompt = "Drücke ENTER zum Beenden. / Press ENTER to exit."


def main():
    global crash_prompt
    pre = argparse.ArgumentParser(add_help=False)
    pre.add_argument("--lang")
    locale = Locale(i18n.choose(pre.parse_known_args()[0].lang))
    t = locale.ui
    crash_prompt = t("cli.crash_exit")

    parser = argparse.ArgumentParser(prog="roomie-assistant", description=t("cli.description"))
    parser.add_argument("--lang", choices=i18n.available(), help=t("cli.lang_help"))
    parser.add_argument("--speed", choices=SPEED, default="medium", help=t("cli.speed_help"))
    parser.add_argument("--colors", choices=("grey", "off"),
                        default="off" if os.environ.get("NO_COLOR") else "grey",
                        help=t("cli.colors_help"))
    parser.add_argument("--size", choices=("auto",) + tuple(layout.LAYOUTS), default="auto",
                        help=t("cli.size_help"))
    parser.add_argument("--chapter", type=int, choices=range(len(locale.step_titles) + 1),
                        default=0, help=t("cli.chapter_help"))
    parser.add_argument("--simulate-failure", action="store_true", help=t("cli.failure_help"))
    args = parser.parse_args()

    if not (sys.stdin.isatty() and sys.stdout.isatty()):
        print(t("cli.not_a_tty"))
        return 1
    if not enable_vt_mode():
        print(t("cli.no_vt"))
        return 1

    theme = make_grey_theme(supports_truecolor()) if args.colors == "grey" else MONO_THEME
    if args.size == "auto":
        size = shutil.get_terminal_size()
        screen = layout.choose(size.columns, size.lines)
    else:
        screen = layout.LAYOUTS[args.size]
    try:
        with Keyboard() as kb, Screen():
            Assistant(kb, theme, SPEED[args.speed], args.simulate_failure,
                      locale, screen).run(args.chapter)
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
            input("\n" + crash_prompt)
        sys.exit(1)
