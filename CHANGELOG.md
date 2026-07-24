# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Fixed

- LNS16 decode reconstructed the fractional exponent with a linear
  `1 + x` approximation across the whole interval instead of `b^x`, and the
  integer-octave LUT generator assumed `2^11 * ln(b) == 1`. Both are now exact
  LUT lookups; round-trip SNR on the reference clip rose from ~17.9 dB to
  ~61.2 dB (max abs error 5779 -> 44).

### Added

- Saturating clamp on the decode output before narrowing to `int16_t`.

## [0.0.1]

### Added

- Initial project scaffolding: CMake build producing the `lodec` executable.
- `AGENTS.md` with project, coding, and codec-engineering guidance.

[Unreleased]: https://github.com/Dmytro-K/lodec/commits/master
