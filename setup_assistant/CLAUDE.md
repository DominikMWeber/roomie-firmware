# user_scripts — roomie-Assistent

End-user helper scripts that ship alongside the firmware (not part of the PlatformIO build).
Currently one: the `roomie_assistant` package, a terminal assistant that walks a user through
preparing their roomie's SD cards and sound files (and, from phase 5, flashing the firmware).

**Roadmap** (approved plan, phases done in order, on branch `feature/setup-assistant-i18n`):
1. ✔ package/module split
2. ✔ texts moved to `locales/de/*.md` (one file per chapter, not per page — pages only exist
   after wrapping) + `ui.toml`
3. ✔ English + language selection
4. real conversion via PyAV (`av` wheels bundle FFmpeg; `av.AudioResampler(format="s16",
   layout="mono", rate=16000)`, then peak-normalize to ~55 %); keep the simulation as an option
5. firmware flasher as the last chapter: esptool's Python API, firmware files bundled in the
   assistant ZIP by CI (`bootloader.bin` 0x0, `partitions.bin` 0x8000, `ota_data_initial.bin`
   0xe000, app 0x10000 + a `flash.json`), flashed as **separate images, not `merge-bin`** (that
   pads gaps with 0xFF and would wipe `nvs` at 0x9000 = WiFi credentials). Port detection via
   `serial.tools.list_ports` for both USB-UART bridges (CP210x/CH34x/FTDI) and the S3's native
   USB-CDC (`303A:1001`). The German chapter text is written by the user.
6. delivery as ZIP + `start-windows.bat`/`start-mac-linux.sh` that install uv if missing and run
   `uv run --frozen roomie-assistant`; a release workflow builds the ZIP

**Paused after phase 3** (2026-10-17): the user is testing the assistant as it stands. Don't
start phase 4 until they say so; fold their test feedback in first. Since then the work has been
UX iteration from that feedback (task boxes, JA confirmation, one large screen size, start
menu — see "Design language"); phase 4 has **not** started.

## Files

- `roomie_assistant/locales/de/*.md` — **the content, and its single source of truth** (German).
  Started as the user's spec `roomie-assistant.txt` (deleted; see git history), moved over
  verbatim. Texts were spell-checked only. The wording is the user's own, so **don't rephrase
  it**; new German texts (e.g. the flasher chapter) are written by the user.
- `roomie_assistant/locales/<lang>/` — `NN_*.md` (one file per chapter; format documented in
  `content.py`'s docstring) and `ui.toml` (short UI strings: hints, header, conversion phases,
  CLI help). Missing keys/chapters in a language fall back to `de`. File names are English and
  identical across languages.
- `roomie_assistant/` — the assistant itself (see "Architecture"); `tests/` — pytest.
- `pyproject.toml`, `.python-version`, `uv.lock` (tracked) — uv project; run with
  `uv run roomie-assistant`, or without uv via `python -m roomie_assistant`. Re-run `uv lock`
  after changing dependencies. uv installs the package editable, so `APP_DIR` stays this folder.
- `roomie-logo-small.png` — the mascot reference (single teal blob, leaf ears, big eyes, open
  smile). `roomie-companions2.png` (two figures: dark robot + blob) was the earlier reference and
  is **no longer used** for the mascot.
- `TODO_*` (empty files, names are the notes) — user's open ideas: be less hand-holding (e.g. SD
  formatting), a firmware flasher in the same style (= phase 5). The start-screen option to only
  flash or only convert is **done** (start menu, see below); its `TODO_` file is the user's to
  delete.
  `TODO_Musik` + the untracked `NotJamMusicPack_ogg/`/`*.ogg`/`*.zip` files: background music,
  **parked by the user** — don't work on it, don't commit those files.

## Status: prototype

User guidance and design language only. **Sound conversion is simulated** (fake progress bars,
box titled `KONVERTIERUNG · SIMULATION`, no files written). Real conversion target, per the texts
and firmware: `.raw`, PCM signed 16-bit, mono, 16 kHz (the firmware's system rate), peak
normalized to ~50–60 % of full scale. Output names: `in.raw`, `out.raw`, `startup.raw`,
`reject.raw`, `notify.raw`. Input formats: MP3, WAV, FLAC, OGG, AAC, M4A. Exactly 5 input files
expected in the assistant's folder (`APP_DIR` in `roomie_assistant/__init__.py` = the folder
containing the package, i.e. the ZIP root).

**Not yet tested on real Windows**, the main target (the texts talk about Windows Explorer and
"Dieser PC"). Only tested on Linux via a pty harness. In particular, check that `msvcrt` key
handling works, that Backspace arrives as `\x08`, and that language detection via
`GetUserDefaultUILanguage()` picks the right language.

## Hard constraints

- **Runs via uv** (Python ≥ 3.11, pinned in `.python-version`); uv fetches Python and the
  dependencies, so third-party packages are fine as long as they ship wheels for Windows, macOS
  and Linux (planned: `av`, `esptool`, `pyserial`). The code so far is still stdlib-only. Pillow
  was used only offline, to design the sprite; it is not a runtime dependency.
- Must work in the Windows console (Win10+): VT mode is enabled via `SetConsoleMode` with
  `ENABLE_VIRTUAL_TERMINAL_PROCESSING`. A double-click start keeps the window open on a crash.
- Stick to glyphs present in Consolas/CP437: `╔═╗║╚╝ ┌─┐│└┘ ▀▄█░▓ ► ◄ ▼ ↑ ↓ ■ ·`. Avoid emoji,
  `…`, `●`, `▶`. (The test allows CP437 plus `►◄▼↑↓`, which Python's cp437 codec maps to control
  characters.)
- **One fixed screen size, 100×29 + hint row** (user decision; `ui/layout.py`): fits the Windows
  console default 120×30; stage 21 rows, 96-char text lines. Centered in a bigger window. A
  second small 64×23 size (for 80×24 Linux/macOS terminals, auto-picked at startup, `--size`)
  existed briefly and was **removed as over-engineering** at the user's request — don't
  reintroduce size variants. If the window is too small, a "window too small" message
  (`screen.too_small`) replaces the picture; keys are ignored meanwhile and flushed once it fits
  again (otherwise ENTERs typed "blind" skip pages).

## Design language (user decisions)

- **Pokémon Red/Blue style:** a dialog box with typewriter text (ENTER completes the page, a
  second ENTER advances) and a blinking `▼` at the bottom-right of the frame. Up to 4 lines per
  page. The box has a Pokémon-style double-line frame.
- **Colors:** grey background, black text (the user replaced the initial Game Boy green). Titles
  and highlights are inverted. `--colors off` is a monochrome fallback, and `NO_COLOR` is
  honored. Truecolor is used on Windows or when `COLORTERM=truecolor`, otherwise 256 colors.
- **Layout:** the dialog box sits at the **top** of the screen (user request). The header text
  (`ROOMIE-ASSISTENT`, `SCHRITT n/4 [■■··]`; the step count is that of the chosen flow)
  lives in the box's top border. Below it is the
  "stage": the mascot, info/task boxes (shown like Pokémon menus while the matching text is
  read), a step title card, the start menu, or the conversion screen.
- **Mascot:** a pixel sprite, not ASCII art. The user wanted it "more defined, closer to the
  logo". 40×40 px (20 text rows; replaced the original 30×28 px sprite when the screen got
  bigger — redrawn, not scaled: leaf-shaped ears, round eyes with a highlight). Rendered as
  half-blocks (`▀`, fg = upper pixel, bg = lower pixel), so
  each text row holds two square pixels. It blinks, the mouth closes/opens while talking, and it
  bounces on the final screen.
- **Title screen:** a pixel-font "roomie" wordmark with a drop shadow, "~ Assistenten-Edition ~"
  (a nod to "Rote/Blaue Edition"), the mascot and a blinking "► DRÜCKE ENTER ◄" in the last row.
- **Step transitions:** a top-down `▓` wipe (like the Pokémon battle transition) before each step's
  title card. It plays only when moving forward.
- **"Nerdy" progress bar** (wording from the spec): one HP-bar-style `KONV:[████░░░]` per file,
  plus a current-phase line (decode → resample 16 kHz → downmix mono → normalize → write s16le)
  and a scrolling hex-dump line.
- **Info vs. task (user decision):** the user must see at a glance whether a page only informs
  or asks them to *do* something. **Info boxes** (`::: lists`): single frame `┌─┐`, plain title,
  `►`/`1.` items. **Task boxes** (`::: task`): double frame, inverted title prefixed
  "AUFGABE: " (`box.task_prefix`), `[ ]` checkbox items. In a `::: task` block only the **last**
  box is the task; boxes above it are drawn as info (step 4: DATEINAMEN info + SO GEHT'S task).
  Exactly one task per chapter (exceptions: the placeholder `05_flash`, and the welcome in the
  flash/convert flows, whose task is `only=full`), and it must carry **all info needed to do it**
  (user decision;
  e.g. the 5-sounds task lists durations *and* allowed formats — use `> note` lines in a box for
  info that isn't a checkbox item).
- **Info pages announce, task pages instruct (user decision):** texts outside a task box are
  phrased as a preview ("In diesem Schritt wirst Du Dir gleich …", "Als Nächstes müssen wir
  gleich …", "Die Klangdateien müssen später …"), never as an imperative, so the user only feels
  asked to act on a task page.
- **Every task page tells the user to act (user decision):** its text starts the instruction
  with the fixed cue **"Jetzt bist Du dran:"** ("Now it's your turn:") plus a task-specific
  request that points at the box below ("… befolge die Schritte unten!"). Info pages never use
  that cue.
- **Start menu (user decision):** the mascot greets first (welcome pages before `::: choose`),
  then a Pokémon-style menu on the stage offers three flows (`content.FLOWS`, in menu order):
  **full** (all chapters), **flash** (welcome + `05_flash`, still a **placeholder** page until
  phase 5 — the user chose to show the option already) and **convert** (welcome + step 3 only).
  ↑/↓ + ENTER (`Assistant.wait_menu()`, `draw_choose()`), labels in `ui.toml` `[start_menu]`.
  Blocks after the menu are limited with `only=full|flash|convert`; the page list up to and
  including the menu must be identical in every flow (tested), because `run()` swaps the list
  after the menu without moving the index. BACKSPACE in the menu goes back to the greeting;
  BACKSPACE from a flow's first page returns to the menu, and a new choice switches the flow.
  **Steps are renumbered per flow** ("SCHRITT 1/1" when only converting); the card stage carries
  its title, each entry carries `total`. The convert-only flow has its own intro (without "Du
  hast beide SD-Karten formatiert …") and ends on a mascot page after a successful conversion.
- **JA confirmation at the end of every task (user decision):** the text page that belongs to a
  task ends with a task-specific question on its own line ("Hast Du beide SD-Karten erfolgreich
  formatiert?", a trailing `\` in the `.md` forces the break), and a Pokémon-style box with a
  single "► JA" opens at the right of the dialog box (`Assistant.wait_confirm()`,
  `draw_menu()`). ENTER = JA = next page; BACKSPACE goes back one page as everywhere. Keys
  pressed before the box appears are flushed; the hint row shows `hint.confirm` meanwhile.
  `flow.py` marks that page `confirm` and wraps it narrower (`menu_width()`) so text never runs
  under the box. History: a plain-text "Hast Du …? Dann drücke ENTER" version was rejected; a
  JA/NEIN box (NEIN = back, arrow keys) was built and then **cut to JA only** by the user — NEIN
  only duplicated BACKSPACE. Don't bring back NEIN. Never next to an info
  box. Enforced by `test_every_chapter_has_one_task_ending_with_a_question` (instruction before
  the question, everything on one page beside the box) and
  `test_confirm_pages_keep_text_clear_of_the_menu`.
- **No "Drücke ENTER" prompts in the texts at all (user decision):** the blinking ▼ says
  "continue", the JA box confirms tasks, and the welcome's hint row teaches ENTER/BACKSPACE.
  The welcome's "Mit ENTER kannst Du Dich … klicken", the title cards' "Drücke ENTER, um mit
  diesem Schritt zu starten" and the failure page's "Drücke ENTER, um mich zu beenden" were all
  removed. Enforced by the rule test (no "ENTER" in any chapter text).
- **Navigation hint only at the start:** the hint row shows "ENTER ► weiter   RÜCKTASTE ◄
  zurück" only during the welcome chapter (`Assistant.nav_hint()`); from step 1 on it is empty
  apart from "STRG+C ► beenden". Exceptions, because they introduce their own keys: the start
  menu (`hint.choose`, "↑↓ ► wählen   ENTER ► bestätigen"), the JA box (`hint.confirm`) and the
  conversion ("Bitte warten...").
- **Step overview** ("DEINE 4 SCHRITTE", full flow only): numbered titles of the full flow's
  chapters (`{#steps}`, not the flash placeholder), without a "Schritt: " prefix, each on one
  line (89 characters per title fit). Tested.
- `**bold**` and `*italic*` in texts both render as inverted highlights. They are **not**
  uppercased, because file names like `in.raw` must keep their case.

## Architecture of roomie_assistant

Modules: `cli.py` (argparse, `run()` entry point), `i18n.py` (`Locale`: loads `ui.toml` +
chapters, `locale.ui("hint.nav", ...)`), `content.py` (chapter `.md` parser → `Chapter`/`Block`/
`Box`, resolves reused boxes `{#id}` and the generated `{#steps}` list; `FLOWS` = which chapter
files each flow uses), `flow.py` (the page list), `steps/convert.py` (sound file lookup; real
conversion goes here, no UI code),
`ui/layout.py` (screen grid),
`ui/theme.py`, `ui/sprites.py`, `ui/canvas.py` (markup, wrapping, `Canvas`),
`ui/terminal.py` (`Keyboard`, `Screen`, VT mode), `ui/assistant.py` (`Assistant`). Rule:
`steps/*` never touch the terminal; `ui/*` knows nothing about audio/esptool details.

- `build_script(locale, flow)` turns the flow's chapters into a **flat list of pages** (one
  `say()` per `:::` block, skipping blocks whose `only=` excludes the flow; a chapter's `# title`
  becomes `chapter(n, title, heading)` with `n` counted per flow, `::: run convert` becomes
  `convert`). One page is one dialog box full of text, plus the stage to show. Long texts are
  split into several pages automatically. Page fields: `stage` (`("card", n, title)` for title
  cards), `when` (`"ok"`/`"fail"`: shown depending on the conversion result), `end` (ENTER
  exits), `finished`, `confirm` (JA box), `choose` (start menu), `total` (steps in this flow),
  `wipe`. Entries of kind `convert` run the conversion and carry none of the page fields.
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
  left half, keep every row 20 chars, and move the override coordinates along if the eyes or
  mouth move.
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

- **Read one key per poll** (POSIX `os.read(fd, 1)`; after `ESC` read at most the 2 bytes of an
  arrow sequence `[A`/`[B`/`OA`/`OB` → `up`/`down`, drain only other sequences; Windows:
  `\xe0`/`\x00` + `H`/`P`). Arrow keys are only used by the start menu.
  Reading 64 bytes merged buffered keys, so `\r\r\x7f` became a single "back" and could loop
  forever between two pages.
- **Flush input after non-interactive animations** (the wipe and the conversion) with
  `Keyboard.flush()`. Otherwise keys pressed during the animation act afterwards.
- How the sprite was made: plain downscaling of the logo loses the thin outline. What worked was
  flood-filling the background and sticker border from the corners at full resolution to get the
  silhouette, majority-voting colors per target pixel, adding a 1-px outline algorithmically, and
  then hand-cleaning the eyes, mouth and belly. The 40×40 sprite was made the same way (cut the
  mask above the "roomie" text at y≈221 of the 300 px logo; luminance → grey palette: <75 `X`,
  <110 `d`, <160 `m`, else `l`, yellow tongue `y`, eye white `w`; `X` wins a cell at ≥30 %), then
  redrawn by hand as a symmetric left half in the style of the original 30×28 sprite (git
  history). Its first draft had pointy ears and square "glasses" eyes; widened leaf ears and
  rounded eyes fixed that.

## Testing (no real terminal available to Claude)

- **Unit tests:** `uv run pytest` — `.md` parser (incl. error messages with file:line), and per
  language: UI keys/placeholders and chapter structure match `de`, only CP437 glyphs (plus
  `►◄▼↑↓`), step titles fit the screen, every page's stage fits in every flow (each page is
  actually composed), the task/question/no-ENTER rules, the JA box never covers text, flows
  share the pages up to the menu, steps are renumbered per flow, `wait_confirm()`/`wait_menu()`
  key handling, language detection. Run them after any text edit — they're the translator's
  safety net.
- **Refactoring check:** before moving code or texts, dump all pages and `compose()` canvases
  (chars, styles and `render()` output, for every theme) to JSON, and diff after. Phases 1 and 2
  were verified byte-identical this way.
- **Layout:** import the package with `sys.dont_write_bytecode = True` (otherwise `__pycache__`
  lands in this folder). Build an `Assistant(None, theme, 0, False, Locale())`, set
  `page`/`reveal`/`stage`, and dump `compose().chars` as text. Or render the canvas to a PNG with
  PIL plus DejaVu Sans Mono, drawing `▀` as two colored rectangles, to actually look at it.
- **Navigation logic:** monkeypatch `draw`, `type_page`, `wait_key` (to pop scripted keys) and
  `simulate_conversion`, then log `show()` calls. `wait_confirm()` and `wait_menu()` are tested
  with a fake keyboard (`tests/test_locales.py::FakeKeyboard`). In a pty, send arrow keys as
  `\x1b[A`/`\x1b[B`; a captured stream also holds frames drawn *before* a key was processed, so
  check the last frame (e.g. split on the header `ROOMIE-ASSISTENT`), not the whole stream.
- **End-to-end:** drive the real script through `pty.fork()`, send keys on a timer, and
  **SIGKILL the child on timeout** (a harness that only waits hangs forever). Never use
  `pkill -f roomie-assistant...`: the pattern matches the invoking shell's own command line and
  kills it — the same goes for `ps … | grep roomie` as a leftover check (it lists the shell
  itself); use `ps -C python3 -o pid,args`. Set the pty size with `TIOCSWINSZ` (120×30; 80×24
  shows "window too small"), and run with `LANG=de_DE.UTF-8` when checking German texts (the
  shell here is `en_US`). Keep any outer `timeout` longer than the harness's own, or the child
  survives. To test resizing, change `TIOCSWINSZ` and send `SIGWINCH`.
