# roomie Firmware

## Versioning & Releases

Every build gets a version string from `git describe --tags --always --dirty` (see
`generate_fw_version.py` for how this works).

**Key points:**

- Most commits need no tag. A tag only marks an official release.
- Normal work happens on `develop` (or a `feature/*` branch merged into it) — no tagging needed.
  Builds just show how many commits past the last release they are, e.g. `v0.1.0-3-gabc1234`.
- You pick the version number yourself (`MAJOR.MINOR.PATCH`) — nothing computes it for you:
  - **MAJOR** — breaking hardware/protocol change
  - **MINOR** — new feature, backwards compatible
  - **PATCH** — bugfix only
- A `-dirty` suffix means uncommitted changes are present — never flash that build to real hardware.

**To release a new version**, merge `develop` into `main` and tag the result:

```bash
git checkout main
git merge --no-ff develop -m "Merge develop into main for v1.3.2 release"
git tag -a v1.3.2 -m "Release 1.3.2 - fix audio dropout"
git push origin main
git push origin v1.3.2
```

- `--no-ff` keeps an explicit merge commit marking the release point, even when `main` has no
  diverging commits and the merge would otherwise fast-forward.
- Pushing the tag starts `.github/workflows/release.yml`, which builds the firmware, names it
  `roomie-v1.3.2.bin`, and creates a GitHub Release with that file attached.

## Firmware Updates via SD Card

Copy a built firmware image onto the SD card as `/firmware.bin` and power-cycle the device — on
boot it checks for this file and, if it's eligible, flashes it to the inactive OTA slot and
reboots into it.

**Key points:**

- Only an exact clean release tag (`vX.Y.Z`, no `-N-gHASH`/`-dirty` suffix) is ever auto-flashed —
  a dev/dirty build on the SD card is ignored, never applied automatically.
- The candidate must also be numerically newer than the running version (unless the *running*
  firmware is itself a dev build, in which case any clean-tagged candidate is accepted, since a dev
  build was never meant to stay on production hardware).
- Safe by construction: the bootloader's own rollback support automatically reverts to the previous
  image if the new one crashes before it's confirmed healthy (reaching `FSM_STATE_READY` once). If
  that happens, the same broken version is not retried automatically — replace the SD card image
  with a different (fixed) version, or factory-reset, to try again.
- See `CLAUDE.md` for the full design (module boundaries, NVS retry-guard, verification steps).
