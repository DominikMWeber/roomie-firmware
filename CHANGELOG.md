# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Firmware version injection via `git describe`, embedded as a searchable
  binary marker (`strings firmware.bin | grep FW_VERSION`).
- GitHub Actions CI: build on push to `develop`/`main` and PRs to `develop`;
  release build + GitHub release on `v*` tag push.
- Git Flow branching: `develop` as the integration branch, `main` reserved
  for tagged releases.

## [0.1.0] - 2026-07-24

Initial versioned baseline, tagged to bootstrap `git describe`.
