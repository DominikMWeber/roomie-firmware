# roomie Firmware

## Versioning & Releases

Every build gets a version string from `git describe --tags --always --dirty` (see
`generate_fw_version.py` for how this works). Most commits don't need a tag, a tag is only for
marking an official release:

- **Normal work** happens on `develop` (or a `feature/*` branch that gets merged into `develop`).
  You don't add a tag here. Builds just show how many commits they are past the last release, like
  `v0.1.0-3-gabc1234`.
- **To release a new version**, add a tag:
  1. Merge `develop` into `main`.
  2. Tag that commit on `main`:
     ```bash
     git tag -a v1.3.2 -m "Release 1.3.2 - fix audio dropout"
     git push origin v1.3.2
     ```
  3. Pushing the tag starts `.github/workflows/release.yml`. It builds the firmware, names it
     `roomie-v1.3.2.bin`, and creates a GitHub Release with that file attached.
- You pick the version number yourself (`MAJOR.MINOR.PATCH`), based on what changed: a breaking
  hardware/protocol change, a new feature that still works with older hardware, or just a bugfix.
  Nothing picks the next number for you automatically.
