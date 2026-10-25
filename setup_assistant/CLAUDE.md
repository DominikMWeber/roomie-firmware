# user_scripts — roomie-Assistent

End-user helper scripts that ship alongside the firmware (not part of the PlatformIO build).
Currently one: the `roomie_assistant` package, a terminal assistant that walks a user through
preparing their roomie's SD cards and sound files (and, from phase 5, flashing the firmware).

**Roadmap** (approved plan, phases done in order, on branch `feature/setup-assistant-i18n`):
1. ✔ package/module split
2. ✔ texts moved to `locales/de/*.md` (one file per chapter, not per page — pages only exist
   after wrapping) + `ui.toml`
3. ✔ English + language selection
4. ✔ real conversion via PyAV (see "Sound conversion"); the simulation stays as `--simulate`
5. ✔ firmware flasher, see "Firmware flasher"; **verified on real hardware** by the user
   (2026-10-21, native USB). The
   German chapter text is still Claude's placeholder; the user writes it.
6. delivery as ZIP + `start-windows.bat`/`start-mac-linux.sh` that install uv if missing and run
   `uv run --frozen roomie-assistant`; a release workflow builds the ZIP. **Start scripts done**
   (2026-10-25, see "Start scripts"), **release workflow done** (see "Release ZIP"); the
   workflow itself runs for the first time on the next real tag push

After phase 3 (2026-10-17) the user tested the assistant and the work turned into UX iteration
from that feedback (task boxes, ERLEDIGT confirmation, one large screen size, start menu, Profi
question — see "Design language"). Phase 4 was started at the user's request on 2026-10-21.

## TODO

- [x] **One roomie per run** (user decision, 2026-10-21): the whole assistant handles a single
  roomie per run (flasher included); all texts were switched to the singular ("1x fertig
  aufgebauter roomie", "die SD-Karte", …). Setting up a second roomie = running it again (the
  converted `.raw` files are still in the folder).
- [x] **CI packaging of the firmware for the flasher** (phase 6): `release.yml` builds the
  assistant ZIP, see "Release ZIP".
- [x] **Windows on ARM** (phase 6): `cryptography` (needed by esptool) has no `win_arm64` wheel,
  so uv would try to compile it and fail. `start-windows.bat` runs an x64 Python there
  (emulated), `UV_PYTHON=cpython-3.12-windows-x86_64-none`. Also: esptool is
  sdist-only on PyPI, so uv builds it on first run (needs internet; pure Python, works).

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
- `tools/make_sprite.py`, `tools/make_wordmark.py` — generated the mascot and the wordmark from
  `roomie-logo-small.png`. The user deleted that logo (and the old `roomie-companions2.png`,
  the `TODO_*` note files and the background-music files) on 2026-10-21 as no longer needed;
  to regenerate, restore it from git history (`git show a8f9227:setup_assistant/roomie-logo-small.png`).
  Open idea from the deleted TODOs: be less hand-holding (e.g. SD formatting). Background
  music was dropped.

## Start scripts (`start-windows.bat`, `start-mac-linux.sh`)

The end user's entry point in the ZIP root. Both `cd` to their own folder, find uv (PATH, then
the installer's default `~/.local/bin` / `%USERPROFILE%\.local\bin`), otherwise install it with
Astral's official installer (`install.sh` via curl/wget, `install.ps1` via PowerShell) with
`UV_NO_MODIFY_PATH=1` (no shell profile / user PATH changes; the scripts find uv themselves), then
run `uv run --frozen --no-dev roomie-assistant` with the arguments passed through. `--no-dev`
matters: plain `uv run` would also install the `dev` group (pytest).

- Windows on ARM: the `.bat` sets `UV_PYTHON=cpython-3.12-windows-x86_64-none` when
  `PROCESSOR_ARCHITECTURE` is `ARM64` (see TODO above; overrides `.python-version`).
- The `.bat` pauses only if uv itself failed: exit code 1 is the assistant's own crash (it already
  waited for ENTER, `cli.run()`), 130 is CTRL+C. uv's own errors exit with 2. CTRL+C still gets
  cmd's "Batchvorgang abbrechen (J/N)?" prompt; can't be avoided from a `.bat`.
- Line endings are pinned in `.gitattributes` (`.bat` CRLF, `.sh` LF); the `.sh` is tracked as
  executable. The release ZIP keeps that mode bit (`git archive` + `zip`, see "Release ZIP").
- **Tested on Linux only:** fresh copy of the tracked files + empty `HOME` + uv not on PATH →
  uv got installed, Python + deps fetched, `--help` ran (~9 s), no dev deps, `APP_DIR` = the copy.
  The `.bat` is untested (no Windows here).
- macOS: a `.sh` doesn't open in Terminal on double-click (a `.command` would, but Gatekeeper
  blocks unsigned downloaded ones); users run `sh start-mac-linux.sh` in Terminal.

## Release ZIP (`.github/workflows/release.yml`)

On a `v*` tag, after the firmware build: `uv run --frozen pytest` here (also in `build.yml` on
every push/PR), then `git archive HEAD:setup_assistant` into `dist/roomie-assistant-<version>/`,
`tools/package_firmware.py` writes its `firmware/` (it refuses anything but a clean `vX.Y.Z`, which
is the release's clean-tag gate), `zip -r` → `roomie-assistant-<version>.zip`, published next to
`roomie-<version>.bin`. Developer-only files (`tests/`, `tools/`, `CLAUDE.md`, `.gitignore`,
`.gitattributes`) are kept out via `export-ignore` in `.gitattributes` — add new dev-only files
there. `git archive` applies the `eol` attributes (CRLF `.bat`) and keeps the `.sh` mode.
Releases are tagged on `main`, so the assistant only ships once this branch reached `main`.
Dry-run locally (2026-10-25, with `--allow-dev` on a dev build): the ZIP's contents were as
expected, and the unpacked ZIP started via `start-mac-linux.sh`.

## Status: prototype

User guidance, design language, the real sound conversion and the firmware flasher (works on
real hardware; its chapter texts are still placeholders). Conversion target, per the texts and firmware: `.raw`, PCM
signed 16-bit, mono, 16 kHz (the firmware's system rate), peak normalized to ~50–60 % of full scale. Output names: `in.raw`, `out.raw`, `startup.raw`,
`reject.raw`, `notify.raw`. Input formats: MP3, WAV, FLAC, OGG, AAC, M4A. **Renaming comes
before converting** (user decision): the user names the 5 input files `in`/`out`/`startup`/
`reject`/`notify` + their original extension, so the converter knows each file's function
(length limit) and writes `in.raw` etc. directly (`steps/convert.py`: `SOUND_NAMES`). Exactly
5 input files expected in the assistant's folder (`APP_DIR` in `roomie_assistant/__init__.py` = the folder
containing the package, i.e. the ZIP root).

**Not yet tested on real Windows**, the main target (the texts talk about Windows Explorer and
"Dieser PC"). Only tested on Linux via a pty harness. In particular, check that `msvcrt` key
handling works, that Backspace arrives as `\x08`, and that language detection via
`GetUserDefaultUILanguage()` picks the right language.

## Sound conversion (`steps/convert.py`)

- `find_sound_files(folder)` → `{name: path}` for `in`/`out`/`startup`/`reject`/`notify` with an
  `AUDIO_EXTENSIONS` suffix (case-insensitive). The format list (MP3, WAV, FLAC, OGG, AAC, M4A)
  was reviewed and kept by the user; PyAV's bundled FFmpeg also decodes Opus-in-OGG, ALAC,
  AIFF, WMA.
- `convert_file(src, dst, max_seconds)` is a generator of `(phase, fraction, bytes)` events:
  `decode` (fraction from the decoded samples vs. the file's length, capped at the trim length;
  `None` if the file reports no length), `trim`, `normalize`, `write`. It picks the first audio
  stream (MP3/M4A cover art is a video stream), resamples with
  `av.AudioResampler(format="s16", layout="mono", rate=16000)`, stops decoding at
  `MAX_SECONDS` (step 1's playing times: 90/90/3/3/10 s) and fades the cut out over 50 ms,
  peak-normalizes to `PEAK` = 55 % (louder or quieter; silence stays silence) and writes
  little-endian. Stdlib `array` only, no numpy. Errors → `ConvertError` (FFmpeg errors, no audio
  stream, no samples).
- It's fast (a 2-minute MP3 in ~0.2 s), so a live bar would only flash. `Assistant.replay()`
  therefore converts each file first and then **replays its real events** over
  `REPLAY_SECONDS` = 0.8 s, with time slots per phase (`PHASE_WEIGHT`, so one-event phases
  like normalize stay readable). Bar: decode 0–80 %, trim/normalize 85 %, write 85–100 %; the
  hex line shows the actual resampled/written bytes. Unknown length → a bouncing `███` block
  in the bar instead of a percentage (user: "if progress per file is not possible show a
  moving ascii icon"). **Missing files are skipped** (user decision: converting only 1 or 2
  files must work): row shows `FEHLT`, phase line `convert.missing` for `SKIP_SECONDS`, the
  rest continues, "fertig: 2/5". Only *no* file at all (`convert.none`) or an unreadable one
  (`convert.aborted`, stops the run) lead to the `when=fail` page. `convert_sounds()` returns
  `"ok"`/`"partial"`/`"fail"` = `conv_result`. Why `partial` needs a warning: the firmware's
  `audio_playback_init()` opens all five `.raw` files at boot and `system_init()` fails if one
  is missing — a partial set only works for *replacing* sounds on cards that already have all
  five (the user's use case: update a single sound). So `when=partial` pages (both flows,
  Claude's draft text) say so and point to BACKSPACE (back to the task, ERLEDIGT re-converts).
- `--simulate` (or `--simulate-failure`) keeps the old fake run on `DEMO_FILES`, box titled
  `… · SIMULATION`. `Assistant.folder` (default `APP_DIR`) is where files are read/written;
  tests point it at `tmp_path`.
- Dependency: `av` (19.x; wheels for Windows x64/arm64, macOS x86_64 ≥ 11 / **arm64 ≥ 14**,
  Linux). Tests generate their audio with the stdlib `wave` module and PyAV's encoders
  (`libmp3lame`, `aac`, `vorbis` needs `strict=experimental`, `libopus` at 48 kHz, `flac`).

## Firmware flasher (`steps/flash.py`, chapter `05_flash.md`)

User decisions (2026-10-21): the final product uses the ESP32-S3's **native USB-CDC**
(USB-Serial/JTAG) port; the flasher is meant for the **initial image**, all later updates go
via SD card, but flashing an update with the assistant must work too (not recommended). **No
version check** before flashing, just flash over whatever is installed. One roomie per run.
The BOOT button exists but needs the housing opened — emergency only, not part of the flow.

- Firmware comes from `<APP_DIR>/firmware/` (gitignored): the four images + `flash.json`
  (`{"version", "chip": "esp32s3", "images": [{"address": "0x...", "file"}]}`), written by
  `tools/package_firmware.py <.pio/build/roomie> firmware` (version from the `FW_VERSION`
  marker in `firmware.bin`; refuses `-N-gHASH`/`-dirty` builds unless `--allow-dev`).
  Addresses: `bootloader.bin` 0x0, `partitions.bin` 0x8000, `ota_data_initial.bin` 0xe000,
  `firmware.bin` 0x10000. **Separate images, never `merge-bin`, never erase**: `nvs` at 0x9000
  (WiFi credentials, SD-update retry history) lies in between and must survive.
  `ota_data_initial.bin` is always written so the board boots the new `app0` even if it ran
  from `app1` after an SD-card update.
- `find_ports()`: serial ports with USB vendor id `0x303A` (Espressif). `flash(port, firmware,
  on_event)`: esptool 5 API (`connect_esp(port, chip="esp32s3")` → `run_stub` →
  `attach_flash` → one `write_flash(..., skip_flashed=True)` per image (unchanged regions,
  e.g. the bootloader, are skipped) → `reset_chip("hard-reset")`). Progress comes from a
  custom esptool logger's `progress_bar()` → `on_event("write", index, fraction)`.
  Errors → `FlashError(kind)`: `permission` (Linux `dialout`), `busy` (port open elsewhere;
  on Windows "Access is denied" means busy), `failed`; classified from the underlying OS
  error, because esptool's `FatalError` text always says "busy or doesn't exist".
- UI: `Assistant.flash_firmware()` waits up to `PORT_WAIT_SECONDS` = 30 for a port, then
  flashes live (no replay; it takes ~10–20 s) in the same progress box as the conversion
  (`draw_progress()`, `FLASH:[...]` per image, phase line, port/version line; on failure
  esptool's first error line instead). Result `ok`/`fail` → `when=` pages; BACKSPACE from the
  fail page returns to the task and ERLEDIGT retries. `--simulate` also fakes the flasher.
- Generic `::: run <action>` (`convert`, `flash`, `check`); `Assistant.result` holds the last
  result.
- Caveats to remember: a flasher-written image gets **no bootloader rollback** (otadata is
  reset, the image isn't "pending verify"); a broken one is fixed by flashing again. Downgrades
  are possible. A newer `firmware.bin` on the SD card overrules the flasher at the next boot.
  If `partitions.csv` ever moves `nvs`, flashing loses the WiFi setup. Secure boot / flash
  encryption would change all of this. If the firmware crash-loops or sleeps, the native USB
  port may vanish → only the BOOT button helps.
- **Gotcha:** esptool's `log` is a proxy to a global logger; after `log.set_logger(...)` with a
  `TemplateLogger`, it wraps it in an adapter that has no `set_logger()`, so restoring via
  `log` fails. `flash()` saves `esp_pylib.logger.EspLog.instance` and puts it back.

## Hard constraints

- **Runs via uv** (Python ≥ 3.11, pinned in `.python-version`); uv fetches Python and the
  dependencies, so third-party packages are fine as long as they ship wheels for Windows, macOS
  and Linux (`av`; planned: `esptool`, `pyserial`). Pillow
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
  reintroduce size variants. If the window is too small, `compose_too_small()` replaces the
  picture: a funny message that already introduces Pipp (`screen.too_small`, user request; text
  is Claude's draft) plus `MASCOT_ASCII` (Pipp squeezed in, pinched eyes) centered in the
  space there is; Pipp is left out if he doesn't fit. Idea considered and dropped: one long
  line that wraps into the mascot at the right width — every resize clears and redraws, so it
  would never line up. Keys are ignored meanwhile and flushed once it fits again (otherwise
  ENTERs typed "blind" skip pages).

## Design language (user decisions)

- **Pokémon Red/Blue style:** a dialog box with typewriter text (ENTER completes the page, a
  second ENTER advances) and a blinking `▼` at the bottom-right of the frame. Up to 4 lines per
  page. The box has a Pokémon-style double-line frame.
- **Colors:** light **Game Boy green** background, dark green text (user decision, 2026-10-18;
  history: started green, the user switched to grey, then back to a light green "like the old
  Game Boy display"). `theme.GREEN_RAMP` maps brightness 0..255 onto the green tones (based on
  the four DMG greens, lightened); the sprite and wordmark are stored as brightness levels and
  tinted through it, so changing the ramp recolors everything. Titles
  and highlights are inverted. `--colors off` is a monochrome fallback, and `NO_COLOR` is
  honored. Truecolor is used on Windows or when `COLORTERM=truecolor`, otherwise 256 colors.
- **Layout:** the dialog box sits at the **top** of the screen (user request). The header text
  (`ROOMIE-ASSISTENT`, `SCHRITT n/4 [■■··]`; the step count is that of the chosen flow)
  lives in the box's top border. Below it is the
  "stage": the mascot, info/task boxes (shown like Pokémon menus while the matching text is
  read), a step title card, the start menu, or the conversion screen.
- **Mascot:** a pixel sprite, not ASCII art. The user wanted it "more defined, closer to the
  logo", and later found the hand-drawn 40×40 version (5 flat greys) "not good". It is now
  **generated from the logo** by `tools/make_sprite.py`: 38×40 px in **16 grey levels with
  anti-aliased edges** and the logo's shading/highlights. 40 px is the maximum height (20 text
  rows on a 21-row stage and on the title screen), so "higher resolution" can only come from
  more grey levels, not more pixels; quadrant/sextant glyphs aren't in CP437. Rendered as
  half-blocks (`▀`, fg = upper pixel, bg = lower pixel), so each text row holds two square
  pixels. It blinks, the mouth closes/opens while talking, and it bounces on the final screen.
- **Title screen:** the "roomie" wordmark in the logo's font (user request; replaced an earlier
  hand-drawn pixel font with drop shadow), 14 px = text rows 0–6, centered,
  then one empty row, the mascot and a blinking "► DRÜCKE ENTER ◄" in the last row. No subtitle
  (user decision: "~ Assistenten-Edition ~" and then "Setup Assistant" were both removed).
- **Step transitions:** a full-screen top-down `▓` wipe (like the Pokémon battle transition)
  before each step's title card. It plays only when moving forward.
- **Step title card (user decision):** no dialog box, no text — only the big card ("2. SCHRITT",
  title, progress badges) centered on the whole screen, with the blinking ▼ on the card's bottom
  frame. The old "n. Schritt: title" dialog text (`chapter.heading`) was removed.
- **"Nerdy" progress bar** (wording from the spec): one HP-bar-style `KONV:[████░░░]` per file,
  plus a current-phase line (decode → 16 kHz mono, trim, normalize, write s16le) and a hex-dump
  line of the real bytes (see "Sound conversion").
- **Info vs. task (user decision):** the user must see at a glance whether a page only informs
  or asks them to *do* something. **Info boxes** (`::: lists`): single frame `┌─┐`, plain title,
  `►`/`1.` items. **Task boxes** (`::: task`): double frame, inverted title prefixed
  "AUFGABE: " (`box.task_prefix`), `[ ]` checkbox items. In a `::: task` block only the **last**
  box is the task; boxes above it are drawn as info (step 3: DATEINAMEN info + VORBEREITUNG task).
  Exactly one task per chapter (per answer of a `::: ask`; the welcome has none),
  and it must carry **all info needed to do it**
  (user decision;
  e.g. the 5-sounds task lists durations *and* allowed formats — use `> note` lines in a box for
  info that isn't a checkbox item; each note is its own paragraph with an empty row above it,
  user decision).
- **Info pages announce, task pages instruct (user decision):** texts outside a task box are
  phrased as a preview ("In diesem Schritt wirst Du Dir gleich …", "Als Nächstes müssen wir
  gleich …", "Die Klangdateien müssen später …"), never as an imperative, so the user only feels
  asked to act on a task page.
- **Every task page tells the user to act (user decision):** its text starts the instruction
  with the fixed cue **"Jetzt bist Du dran:"** ("Now it's your turn:") plus a task-specific
  request that points at the box below ("… befolge die Schritte unten!"). Info pages never use
  that cue.
- **Start menu (user decision):** a hub, not a step. `00_welcome.md` (`content.WELCOME`, in no
  flow) is only the greeting, ending in `::: choose`: a Pokémon-style menu on the stage offering
  four flows (`content.FLOWS`, in menu order): **full** (`00_intro_full` = things you need +
  step overview, then steps 1–5; step 5 = the flasher, added at the user's request; the
  author's closing page moved from the end of step 4 to after a successful flash, without its
  "Stecke die beiden SD-Karten in Deine beiden roomies." because the card is now inserted
  **before** flashing (user decision: the full flow's step-5 task starts with "Stecke die
  SD-Karte mit Deinen Klängen in Deinen roomie", so the roomie boots with its sounds right
  after the flash instead of into the error state; the flash-only flow's task has no card item)), **next** ("Weiteren roomie in Betrieb
  nehmen", user request: `00_intro_next` (reuses `{#needs}`), `02_sd_card`, `04_copy`,
  `05_flash` = 3 steps; the `.raw` files from the first run are reused, so `04_copy` starts with
  `::: run check only=next` (`Assistant.check_sounds()`: the five `.raw` files in the progress
  box, missing ones as FEHLT; any missing → `when=fail` page pointing to the full flow); step 5
  behaves as in the full flow (`only=full,next`); texts are Claude's draft), **flash**
  (`05_flash` alone, the firmware flasher; placeholder texts until the user writes them) and
  **convert** (step 3 only). Each flow
  is its own page list; an untitled chapter at its start is its intro and isn't counted as a
  step. ↑/↓ + ENTER (`Assistant.wait_menu()`, `draw_choose()`), labels in `ui.toml`
  `[start_menu]`. BACKSPACE in the menu goes back to the greeting; BACKSPACE from a flow's first
  page returns to the menu, and a new choice switches the flow. History: the menu used to be a
  page inside every flow's list, `run()` swapped lists after it at the same index, and the full
  intro hid in the welcome behind `only=full` — replaced by this hub/flow split (user agreed it
  felt architecturally dislocated). `only=` is used for flow-specific variants inside a
  chapter (`03_convert.md`, `04_copy.md`, `05_flash.md`).
  **Steps are renumbered per flow** ("SCHRITT 1/1" when only converting); the card stage carries
  its title, each entry carries `total`. The convert-only flow has its own intro (without "Du
  hast beide SD-Karten formatiert …") and ends on a mascot page after a successful conversion.
- **Profi question in step 3 (user request):** after the "Falls Du aber ein Profi bist …" page,
  a `::: ask` menu (same look/keys as the start menu, `draw_choice()`/`wait_choice()`) asks
  "Ich bin kein Profi" / "Ich bin ein Profi". `nopro` → DATEINAMEN info (names without
  extension, `{#names}`) + VORBEREITUNG task (put in folder, rename) + conversion; `pro` → a
  task with the `.raw` names (`{#raw_names}`, reused in step 4) to convert and save the files
  themselves, the conversion is skipped, and the convert-only flow ends on its own finished
  page. Step 4 (`04_copy.md`, "Kopiere Deine Klänge auf die SD-Karten!") only copies the
  `.raw` files; it used to be the rename step, until renaming moved before the conversion.
  Mechanism: an ask's option ids become `when=` conditions for later blocks of the same chapter
  (`Assistant.answers`, `applies()`); answering resets `result`. The task rule is "one task
  per answer". The question, the pro-path texts, the rename task items and step 4's new title
  and task text are Claude's draft, **not yet reviewed** by the user.
- **ERLEDIGT confirmation at the end of every task (user decision):** the text page that belongs
  to a task ends, on its own line (a trailing `\` in the `.md` forces the break), with a
  task-specific prompt to choose the button: "Wenn Du beide SD-Karten formatiert hast, wähle
  ERLEDIGT." / "Once you've formatted both SD cards, choose DONE." A Pokémon-style box with a
  single "► ERLEDIGT" / "► DONE" (`choice.done`) opens at the right of the dialog box
  (`Assistant.wait_confirm()`, `draw_menu()`). ENTER = ERLEDIGT = next page; BACKSPACE goes back one page as everywhere. Keys
  pressed before the box appears are flushed; the hint row shows `hint.confirm` meanwhile.
  `flow.py` marks that page `confirm` and wraps it narrower (`menu_width()`) so text never runs
  under the box. History: a plain-text "Hast Du …? Dann drücke ENTER" version was rejected; a
  JA/NEIN box (NEIN = back, arrow keys) was built and then **cut to JA only** by the user — NEIN
  only duplicated BACKSPACE. Don't bring back NEIN. Later the user replaced JA/YES with
  ERLEDIGT/DONE and the yes/no questions ("Hast Du …?") with the "Wenn …, wähle ERLEDIGT."
  prompts. Never next to an info
  box. Enforced by `test_every_chapter_has_one_task_ending_with_the_done_prompt` (instruction
  before the prompt, everything on one page beside the box) and
  `test_confirm_pages_keep_text_clear_of_the_menu`.
- **No "Drücke ENTER" prompts in the texts (user decision), except the welcome:** the blinking ▼ says
  "continue", the ERLEDIGT box confirms tasks, and the hint row shows ENTER/BACKSPACE.
  The welcome's "Mit ENTER kannst Du Dich … klicken", the title cards' "Drücke ENTER, um mit
  diesem Schritt zu starten" and the failure page's "Drücke ENTER, um mich zu beenden" were all
  removed. Enforced by the rule test (no "ENTER" in any chapter text). Exception (user
  decision): the welcome's greeting explains ENTER/RÜCKTASTE once, so `00_welcome.md` is
  exempt.
- **Navigation hint on every page (user decision):** the hint row always shows "ENTER ► weiter
  RÜCKTASTE ◄ zurück" (`hint.nav`) plus "STRG+C ► beenden" on the right. The start menu
  (`hint.choose`, adds "↑↓ ► wählen") and the ERLEDIGT box (`hint.confirm`) show their own
  variant, also with RÜCKTASTE; the conversion shows "Bitte warten...", the title screen
  "ENTER ► starten". History: the hint used to disappear after the welcome; the user called
  that a bug.
- **Step overview** ("DEINE 4 SCHRITTE", full flow only): numbered titles of the full flow's
  chapters (`{#steps}`, not the flasher chapter), without a "Schritt: " prefix, each on one
  line (89 characters per title fit). Tested.
- `**bold**` and `*italic*` in texts both render as inverted highlights. They are **not**
  uppercased, because file names like `in.raw` must keep their case.
- **Aligned lists (user decision):** runs of spaces typed in a text are kept within a line
  (`wrap_tokens()`), so the DATEINAMEN lists are aligned by hand in the `.md` ("Anruf:   **in**").
  Spaces at a line break are dropped. Translators align their own lists the same way.

## Architecture of roomie_assistant

Code comments and docstrings are in **English** (user decision, translated from German on
2026-10-21); quotes of German UI/chapter text inside them stay German. Parser error messages
(`ContentError`) and test assertion messages are still German.

Modules: `cli.py` (argparse, `run()` entry point), `i18n.py` (`Locale`: loads `ui.toml` +
chapters, `locale.ui("hint.nav", ...)`), `content.py` (chapter `.md` parser → `Chapter`/`Block`/
`Box`, resolves reused boxes `{#id}` and the generated `{#steps}` list; `FLOWS` = which chapter
files each flow uses), `flow.py` (the page list), `steps/convert.py` (sound file lookup and
conversion, no UI code),
`ui/layout.py` (screen grid),
`ui/theme.py`, `ui/sprites.py`, `ui/canvas.py` (markup, wrapping, `Canvas`),
`ui/terminal.py` (`Keyboard`, `Screen`, VT mode), `ui/assistant.py` (`Assistant`). Rule:
`steps/*` never touch the terminal; `ui/*` knows nothing about audio/esptool details.

- `build_script(locale, flow)` turns the flow's chapters into a **flat list of pages** (one
  `say()` per `:::` block, skipping blocks whose `only=` excludes the flow; a chapter's `# title`
  becomes `chapter(n, title)` (a text-less card page) with `n` counted per flow, `::: run convert` becomes
  `convert`). One page is one dialog box full of text, plus the stage to show. Long texts are
  split into several pages automatically. Page fields: `stage` (`("card", n, title)` for title
  cards), `when` (`"ok"`/`"fail"`: shown depending on the conversion result), `end` (ENTER
  exits), `finished`, `confirm` (ERLEDIGT box), `choose` (start menu), `ask` (option ids of a
  `::: ask` menu), `total` (steps in this flow),
  `wipe`. Entries of kind `convert` run the conversion and carry none of the page fields.
- `build_script(locale, None)` is the welcome (step 0, last page = menu). `Assistant.run()`:
  title → `play(welcome)` → `play(flow script)`; `play()` returns `"back"` on BACKSPACE from
  the flow's first page, and `run()` then re-shows the menu (welcome's last page, instantly).
  `--chapter N` skips the welcome and starts in the full flow. `play()` walks a list. **Backspace = one page back** (the user said "previous step";
  I implemented it per page, which also crosses chapters). Ask if per-chapter was meant.
  Pages revisited backwards are shown instantly, without typing or wipe. The `convert` entry is
  skipped when going back and re-run when moving forward again.
- Rendering: a `Canvas` grid of (char, style-key) cells. A theme maps style keys to ANSI. Pixel
  cells use style keys `"p" + top + bottom` (palette chars `.0123456789abcdef`), generated in
  `make_color_theme()`. Every frame is a full redraw with cursor-home in the alternate screen
  buffer, and the terminal is restored on exit or Ctrl+C.
- Sprite data (`ui/sprites.py`): `SPRITE` (full width, `.` = stage background, `0`..`f` =
  brightness k → 17·k, tinted green by the theme) plus `BLINK`/`MOUTH_CLOSED`, lists of `(row, col, pixels)` spans that
  `sprite_pixels()` writes over it. All three are **generated** — don't hand-edit them; change
  `tools/make_sprite.py` (tone curve, blink/mouth shapes drawn onto the full-size logo) and paste
  its output. `theme.PALETTE` has the same 16 levels (256-color mode: nearest xterm color,
  a coarse olive/grey approximation). `WORDMARK` is generated the same way by
  `tools/make_wordmark.py` (the logo's "roomie" text cropped below the mascot's feet,
  box-downsampled to 14 px, anti-aliased; no sharpening and no white sticker rim — both tried,
  both looked muddier). Without colors only levels
  `0`–`5` are drawn, as a block silhouette.
- CLI (English option names, by user decision; help text is localized): `--lang de|en`,
  `--speed fast|medium|slow`, `--colors green|off`, `--chapter N` (start at step N),
  `--simulate`, `--simulate-failure` (both cover conversion and flasher). `--lang` is pre-parsed first so the help is already in that language.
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
- How the sprite is made (`tools/make_sprite.py`, needs Pillow + numpy only offline): flood-fill
  the background and the white sticker border from the corners of the 300 px logo to get the
  silhouette, cut it above the "roomie" text (y≈221), shrink it by 2 px (otherwise a light halo
  of sticker border remains), map luminance through a tone curve (outline → black, teal body
  ≈ 105, green ≈ 165, eye white → white, yellow tongue fixed at 215) so the body stays darker
  than the stage grey, box-downsample with coverage blended over the stage grey, sharpen
  slightly, quantize to 16 levels and drop stray pixels (only the largest blob stays). Blink and
  closed mouth are painted onto the full-size logo first (body color + dark arc) and run through
  the same pipeline; the patches are the differing spans. The earlier hand-drawn sprites (30×28,
  then 40×40 with mirrored left half) are in git history.

## Testing (no real terminal available to Claude)

- **Unit tests:** `uv run pytest` — `.md` parser (incl. error messages with file:line), and per
  language: UI keys/placeholders and chapter structure match `de`, only CP437 glyphs (plus
  `►◄▼↑↓`), step titles fit the screen, every page's stage fits in every flow (each page is
  actually composed), the task/ERLEDIGT-prompt/no-ENTER rules, the ERLEDIGT box never covers text, only
  the welcome ends with the menu, steps are renumbered per flow, `wait_confirm()`/`wait_menu()`
  key handling, language detection; `test_convert.py`: every input format, trimming, fading,
  normalizing, errors, and the Assistant's conversion run; `test_flash.py`: manifest, port
  filter, flashing with a faked esptool (addresses, `skip_flashed`, progress, reset), error
  classification, the Assistant's flash run; `test_canvas.py`: wrapping. Run them
  after any text edit — they're the translator's
  safety net.
- **Refactoring check:** before moving code or texts, dump all pages and `compose()` canvases
  (chars, styles and `render()` output, for every theme) to JSON, and diff after. Phases 1 and 2
  were verified byte-identical this way.
- **Layout:** import the package with `sys.dont_write_bytecode = True` (otherwise `__pycache__`
  lands in this folder). Build an `Assistant(None, theme, 0, False, Locale())`, set
  `page`/`reveal`/`stage`, and dump `compose().chars` as text. Or render the canvas to a PNG with
  PIL plus DejaVu Sans Mono, drawing `▀` as two colored rectangles, to actually look at it.
- **Navigation logic:** monkeypatch `draw`, `type_page`, `wait_key` (to pop scripted keys) and
  `convert_sounds`, then log `show()` calls. `wait_confirm()` and `wait_menu()` are tested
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
