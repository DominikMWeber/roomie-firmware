# user_scripts — roomie-Assistent

End-user helper scripts that ship alongside the firmware (not part of the PlatformIO build).
Currently one: the `roomie_assistant` package, a terminal assistant that walks a user through
preparing their roomie's SD cards and sound files.

**Roadmap** (approved plan, phases done in order): 1. ✔ package/module split, 2. ✔ texts moved to
`locales/de/*.md` (one file per chapter, not per page — pages only exist after wrapping) +
`ui.toml`, 3. ✔ English + language selection, 4. real conversion via PyAV, 5. firmware flasher (esptool, firmware files
bundled in the assistant ZIP, flashed as separate images at their offsets so `nvs` survives),
6. delivery as ZIP + `start-windows.bat`/`start-mac-linux.sh` that install uv if missing and run
`uv run --frozen roomie-assistant`.

## Files

- `roomie_assistant/locales/de/*.md` — **the content, and its single source of truth** (German).
  Started as the user's spec `roomie-assistant.txt` (deleted; see git history), moved over
  verbatim. Texts were spell-checked only. The wording is the user's own, so **don't rephrase
  it**; new German texts (e.g. the flasher chapter) are written by the user.
- `roomie_assistant/locales/<lang>/` — `NN_*.md` (one file per chapter; format documented in
  `content.py`'s docstring) and `ui.toml` (short UI strings: hints, header, conversion phases,
  CLI help). Missing keys/chapters in a language fall back to `de`. File names are English and
  identical across languages.
- `roomie_assistant/` — the prototype implementing that spec (see "Architecture").
- `pyproject.toml`, `.python-version`, `uv.lock` (tracked) — uv project; run with
  `uv run roomie-assistant`, or without uv via `python -m roomie_assistant`. Re-run `uv lock`
  after changing dependencies. uv installs the package editable, so `APP_DIR` stays this folder.
- `roomie-logo-small.png` — the mascot reference (single teal blob, leaf ears, big eyes, open
  smile). `roomie-companions2.png` (two figures: dark robot + blob) was the earlier reference and
  is **no longer used** for the mascot.
- `TODO_*` (empty files, names are the notes) — user's open ideas, not yet acted on: be less
  hand-holding (e.g. SD formatting), a firmware flasher in the same style, and a start-screen
  option to only flash or only convert.

## Status: prototype

User guidance and design language only. **Sound conversion is simulated** (fake progress bars,
box titled `KONVERTIERUNG · SIMULATION`, no files written). Real conversion target, per the spec
and firmware: `.raw`, PCM signed 16-bit, mono, 16 kHz (the firmware's system rate), peak
normalized to ~50–60 % of full scale. Output names: `in.raw`, `out.raw`, `startup.raw`,
`reject.raw`, `notify.raw`. Input formats: MP3, WAV, FLAC, OGG, AAC, M4A. Exactly 5 input files
expected in the assistant's folder (`APP_DIR` in `roomie_assistant/__init__.py` = the folder
containing the package, i.e. the ZIP root).

**Not yet tested on real Windows**, the main target (the spec talks about Windows Explorer and
"Dieser PC"). Only tested on Linux via a pty harness. In particular, check that `msvcrt` key
handling works and that Backspace arrives as `\x08`.

## Hard constraints

- **Runs via uv** (Python ≥ 3.11, pinned in `.python-version`); uv fetches Python and the
  dependencies, so third-party packages are fine as long as they ship wheels for Windows, macOS
  and Linux (planned: `av`, `esptool`, `pyserial`). The code so far is still stdlib-only. Pillow
  was used only offline, to design the sprite; it is not a runtime dependency.
- Must work in the Windows console (Win10+): VT mode is enabled via `SetConsoleMode` with
  `ENABLE_VIRTUAL_TERMINAL_PROCESSING`. A double-click start keeps the window open on a crash.
- Stick to glyphs present in Consolas/CP437: `╔═╗║╚╝ ▀▄█░▓ ► ◄ ▼ ■ ·`. Avoid emoji, `…`, `●`, `▶`.
- Screen is a fixed 64×23 grid plus a hint row (fits 80×24). Smaller terminals get a "Fenster zu
  klein" message instead of garbage.

## Design language (user decisions)

- **Pokémon Red/Blue style:** a dialog box with typewriter text (ENTER completes the page, a
  second ENTER advances) and a blinking `▼` at the bottom-right of the frame. Up to 4 lines per
  page. The box has a Pokémon-style double-line frame.
- **Colors:** grey background, black text (the user replaced the initial Game Boy green). Titles
  and highlights are inverted. `--colors off` is a monochrome fallback, and `NO_COLOR` is
  honored. Truecolor is used on Windows or when `COLORTERM=truecolor`, otherwise 256 colors.
- **Layout:** the dialog box sits at the **top** of the screen (user request). The header text
  (`ROOMIE-ASSISTENT`, `SCHRITT n/4 [■■··]`) lives in the box's top border. Below it is the
  "stage": the mascot, info boxes (lists from the spec, shown like Pokémon menus while the
  matching text is read), a step title card, or the conversion screen.
- **Mascot:** a pixel sprite, not ASCII art. The user wanted it "more defined, closer to the
  logo". It is 30×28 px, rendered as half-blocks (`▀`, fg = upper pixel, bg = lower pixel), so
  each text row holds two square pixels. It blinks, the mouth closes/opens while talking, and it
  bounces on the final screen.
- **Title screen:** a pixel-font "roomie" wordmark with a drop shadow, "~ Assistenten-Edition ~"
  (a nod to "Rote/Blaue Edition"), the mascot and a blinking "► DRÜCKE ENTER ◄".
- **Step transitions:** a top-down `▓` wipe (like the Pokémon battle transition) before each step's
  title card. It plays only when moving forward.
- **"Nerdy" progress bar** (wording from the spec): one HP-bar-style `KONV:[████░░░]` per file,
  plus a current-phase line (decode → resample 16 kHz → downmix mono → normalize → write s16le)
  and a scrolling hex-dump line.
- `**bold**` and `*italic*` in texts both render as inverted highlights. They are **not**
  uppercased, because file names like `in.raw` must keep their case.

## Architecture of roomie_assistant

Modules: `cli.py` (argparse, `run()` entry point), `i18n.py` (`Locale`: loads `ui.toml` +
chapters, `locale.ui("hint.nav", ...)`), `content.py` (chapter `.md` parser → `Chapter`/`Block`/
`Box`, resolves reused boxes `{#id}` and the generated `{#steps}` list), `flow.py` (the page list), `steps/convert.py`
(sound file lookup; real conversion goes here, no UI code), `ui/layout.py` (screen grid),
`ui/theme.py`, `ui/sprites.py`, `ui/canvas.py` (markup, wrapping, `Canvas`),
`ui/terminal.py` (`Keyboard`, `Screen`, VT mode), `ui/assistant.py` (`Assistant`). Rule:
`steps/*` never touch the terminal; `ui/*` knows nothing about audio/esptool details.

- `build_script(locale)` turns the chapters into a **flat list of pages** (one `say()` per
  `:::` block; a chapter's `# title` becomes `chapter(n)`, `::: run convert` becomes `convert`). One page is one dialog box full
  of text, plus the stage to show. Long texts are split into several pages automatically. Special
  entries: `chapter(n)` (title card, `wipe`), `convert` (runs the simulation), pages with
  `when="ok"/"fail"` (shown depending on the conversion result) and `end=True` (ENTER exits).
- `Assistant.run()` walks that list. **Backspace = one page back** (the user said "previous step";
  I implemented it per page, which also crosses chapters). Ask if per-chapter was meant.
  Pages revisited backwards are shown instantly, without typing or wipe. The `convert` entry is
  skipped when going back and re-run when moving forward again.
- Rendering: a `Canvas` grid of (char, style-key) cells. A theme maps style keys to ANSI. Pixel
  cells use style keys `"p" + top + bottom` (palette chars `.XdmlyW`), generated in
  `make_grey_theme()`. Every frame is a full redraw with cursor-home in the alternate screen
  buffer, and the terminal is restored on exit or Ctrl+C.
- Sprite data: `SPRITE_LEFT` holds the **left half only**. `sprite_pixels()` mirrors it, then
  applies overrides (top-left-only gloss, blink, closed mouth) via mirrored coordinates. Edit the
  left half, and keep every row 15 chars.
- CLI (English option names, by user decision; help text is localized): `--lang de|en`,
  `--speed fast|medium|slow`, `--colors grey|off`, `--chapter N` (start at step N),
  `--simulate-failure`. `--lang` is pre-parsed first so the help is already in that language.
- **Language selection** (`i18n.choose()`): `--lang`, else the system language (Windows:
  `GetUserDefaultUILanguage()`, i.e. the display language; POSIX: `LANGUAGE`, `LC_ALL`,
  `LC_MESSAGES`, `LANG`), else **English** for any language without a translation. `de` stays the
  fallback for *missing strings* only. No language picker on the title screen (yet).
- `locales/en/` is Claude's draft translation, **not yet reviewed by the user**. Windows Explorer
  terms follow the English Windows UI ("This PC", "Format...", "Volume label", View > Details).
- The crash prompt ("press ENTER to exit", Windows only) is bilingual until the locale has loaded,
  since loading the locale can itself be what crashes.

## Gotchas found while building

- **Read one key per poll** (POSIX `os.read(fd, 1)`, with escape sequences drained separately).
  Reading 64 bytes merged buffered keys, so `\r\r\x7f` became a single "back" and could loop
  forever between two pages.
- **Flush input after non-interactive animations** (the wipe and the conversion) with
  `Keyboard.flush()`. Otherwise keys pressed during the animation act afterwards.
- How the sprite was made: plain downscaling of the logo loses the thin outline. What worked was
  flood-filling the background and sticker border from the corners at full resolution to get the
  silhouette, majority-voting colors per target pixel, adding a 1-px outline algorithmically, and
  then hand-cleaning the eyes, mouth and belly.

## Testing (no real terminal available to Claude)

- **Unit tests:** `uv run pytest` — `.md` parser (incl. error messages with file:line), and per
  language: UI keys/placeholders and chapter structure match `de`, only CP437 glyphs (plus `►◄▼`,
  which Python's cp437 codec maps to control chars), step titles fit the screen.
- **Refactoring check:** before moving code or texts, dump all pages and `compose()` canvases
  (chars, styles and `render()` output, for every theme) to JSON, and diff after. Phases 1 and 2
  were verified byte-identical this way.

- **Layout:** import the package with `sys.dont_write_bytecode = True` (otherwise `__pycache__`
  lands in this folder). Build an `Assistant(None, theme, 0, False, Locale())`, set
  `page`/`reveal`/`stage`, and dump `compose().chars` as text. Or render the canvas to a PNG with
  PIL plus DejaVu Sans Mono, drawing `▀` as two colored rectangles, to actually look at it.
- **Navigation logic:** monkeypatch `draw`, `type_page`, `wait_key` (to pop scripted keys) and
  `simulate_conversion`, then log `show()` calls.
- **End-to-end:** drive the real script through `pty.fork()`, send keys on a timer, and
  **SIGKILL the child on timeout** (a harness that only waits hangs forever). Never use
  `pkill -f roomie-assistant...`: the pattern matches the invoking shell's own command line and
  kills it.
