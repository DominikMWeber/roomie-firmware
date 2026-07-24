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
