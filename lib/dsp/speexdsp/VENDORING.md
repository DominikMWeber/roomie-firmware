# Vendored SpeexDSP

Source: https://github.com/xiph/speexdsp

Pinned to tag `SpeexDSP-1.2.1`, commit `1b28a0f61bc31162979e1f26f3981fc3637095c8`
(2022-06-13). Fetched 2026-08-24.

This repo doesn't use git submodules for vendored code — a prior submodule
(`lib/emb_dsp_lib`) broke CI because the default `GITHUB_TOKEN` couldn't
authenticate against a private repo for submodule checkout (see the roomie
firmware `CLAUDE.md`). SpeexDSP is a public repo so that specific failure
mode wouldn't recur, but the repo's only established pattern for
non-Arduino-core code is vendoring pre-built source directly under `lib/`
(see `lib/esp_device_drivers/`), so this follows that instead of introducing
a second mechanism.

Only what `speex_echo_cancellation()` (mdf.c) and `speex_preprocess_run()`
(preprocess.c) need was vendored, using the self-contained `smallft.c` FFT
backend to avoid pulling in `kiss_fft` as well. No resampler is vendored —
the mic and speaker in this firmware already run at the same 16 kHz
(`AUDIO_FRAME_SAMPLE_RATE_HZ`), so `speex_echo_cancellation()` never needs
one. No jitter buffer is vendored — this firmware already has its own
prefill/jitter logic (`rx_fifo` in `audio_stream.cpp`).

## Included (byte-for-byte from upstream, unmodified)

- `mdf.c` — the echo canceller (`speex_echo_*`)
- `preprocess.c`, `filterbank.c`, `filterbank.h` — residual echo
  suppression (`speex_preprocess_*`)
- `fftwrap.c`, `fftwrap.h`, `smallft.c`, `smallft.h` — FFT backend
- `arch.h`, `os_support.h`, `math_approx.h`, `pseudofloat.h` — internal
  support headers required by the above
- `speex/speex_echo.h`, `speex/speex_preprocess.h`, `speex/speexdsp_types.h`
  — public API headers
- `COPYING` — upstream BSD license

## Excluded (not needed for AEC + residual suppression on this hardware)

- `resample.c/.h`, `resample_neon.h`, `resample_sse.h` — no resampling needed
- `jitter.c`, `speex/speex_jitter.h` — this firmware has its own jitter
  buffer (`audio_stream.cpp`'s `rx_fifo`)
- `buffer.c`, `speex/speex_buffer.h` — unused ring-buffer helper
- `scal.c` — unused (speex automatic level control, not wired up here)
- `kiss_fft.c`, `kiss_fftr.c`, `_kiss_fft_guts.h`, `kiss_fft.h`,
  `kiss_fftr.h` — avoided via `USE_SMALLFT` in `config.h`
- `bfin.h`, `fixed_arm4.h`, `fixed_arm5e.h`, `fixed_bfin.h`,
  `fixed_debug.h`, `fixed_generic.h`, `misc_bfin.h` — Blackfin/ARM-fixed-point
  targets only; this build uses `FLOATING_POINT` (ESP32-S3 has a hardware FPU)
- `vorbis_psy.h` — unused Vorbis psychoacoustic table
- `speex/speex_resampler.h` — public header for the excluded resampler
- `echo_diagnostic.m`, all `test*.c`, `Makefile.am` — upstream build/test
  tooling, not part of the library itself

## Hand-written (upstream normally generates these via `autogen.sh`/`configure`,
which this project doesn't run)

- `config.h` — defines `FLOATING_POINT`, `USE_SMALLFT`, `EXPORT` (empty).
  Picked up via `-DHAVE_CONFIG_H` in `platformio.ini`'s `build_flags`.
- `speex/speexdsp_config_types.h` — replaces the autoconf `.h.in` template;
  typedefs `spx_int16_t` etc. straight from `<stdint.h>`.

## Updating

Re-fetch the same file list from a newer upstream tag, re-diff
`config.h`/`speexdsp_config_types.h` against the new `.h.in` template for any
new macros that need defining, and update the pinned commit/date above.
