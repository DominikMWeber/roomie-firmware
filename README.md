# roomie Firmware

## Versioning & Releases

Every build gets a version string from `git describe --tags --always --dirty` (see
`generate_fw_version.py` for how this works).

**Key points:**

- Most commits need no tag. A tag only marks an official release.
- Normal work happens on `develop` (or a `feature/*` branch merged into it). No tagging needed
  there. Builds just show how many commits past the last release they are, e.g. `v0.1.0-3-gabc1234`.
- You pick the version number yourself (`MAJOR.MINOR.PATCH`). Nothing computes it for you:
  - **MAJOR**: breaking hardware/protocol change
  - **MINOR**: new feature, backwards compatible
  - **PATCH**: bugfix only
- A `-dirty` suffix means uncommitted changes are present. Never flash that build to real hardware.

**To release a new version**, merge `develop` into `main` and tag the result:

```bash
git checkout main
git merge --no-ff develop -m "Merge develop into main for v1.3.2 release"
git tag -a v1.3.2 -m "Release 1.3.2 - fix audio dropout"
git push origin main
git push origin v1.3.2
```

- `--no-ff` makes sure there is an explicit merge commit marking the release point, even when
  `main` has no other new commits and the merge would otherwise just fast-forward.
- Pushing the tag starts `.github/workflows/release.yml`, which builds the firmware, names it
  `roomie-v1.3.2.bin`, and creates a GitHub Release with that file attached.

## Firmware Updates via SD Card

Copy a built firmware image onto the SD card as `/firmware.bin` and power-cycle the device. On
boot, the firmware checks for this file. If it is eligible, it flashes the file to the inactive
OTA slot and reboots into it.

**Key points:**

- Only an exact clean release tag (`vX.Y.Z`, no `-N-gHASH`/`-dirty` suffix) is ever auto-flashed.
  A dev or dirty build on the SD card is ignored and never applied automatically.
- The candidate must also be a newer version number than the one currently running. The one
  exception: if the running firmware is itself a dev build, any clean-tagged candidate is accepted,
  since a dev build should never stay on real hardware.
- Safe by design: the bootloader's own rollback feature automatically switches back to the
  previous image if the new one crashes before it is confirmed healthy (by reaching
  `FSM_STATE_CONNECT` once). If that happens, the same broken version is not tried again
  automatically. You need to replace the SD card image with a different, fixed version, or do a
  factory reset, to try again.

**NOTE: Only `firmware.bin` is versioned by this update process.** If a new firmware version also
  needs different SD-card content, for example renamed or reformatted audio files, you must update
  that content yourself. Do it in the same step as copying the new `.bin` file. The update process
  does not know about or update anything except the firmware image itself. If you forget this, it
  looks like a failed update: the new firmware will not come up healthy and gets rolled back. There
  is no automatic retry after you fix the SD card. You need a newly tagged version to try again, as
  described above.
