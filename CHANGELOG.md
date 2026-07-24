# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Changed

- Moved per-format availability and exponent-base settings to
  `src/lodec_config.h`; LNS8 and LNS16 are both enabled by default and can be
  disabled independently with CMake options.
- Changed the LNS16 dyadic base shift to 12 and applied a default `13/10`
  anchor power, giving an effective maximum magnitude of about 32797 without
  adding per-sample floating-point work.
- Serialized packed samples explicitly in little-endian byte order and reject
  invalid, overflowing, or partial-buffer lengths.

### Fixed

- LNS16 decode reconstructed the fractional exponent with a linear
  `1 + x` approximation across the whole interval instead of `b^x`. Decode now
  uses a direct exponent LUT with one rounding operation.

### Added

- Saturating clamp on the decode output before narrowing to `int16_t`.
- Selectable LNS8 format with exponent base `1 + 2^-3 = 9/8`.
- Runtime `--format 8|16` CLI selection from one executable.
- CI coverage for both formats in the Debug and Release executables.

## [0.0.1]

### Added

- Initial project scaffolding: CMake build producing the `lodec` executable.
- `AGENTS.md` with project, coding, and codec-engineering guidance.

[Unreleased]: https://github.com/Dmytro-K/lodec/commits/master
