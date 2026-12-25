# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Changed

- `lodec_enc()` and `lodec_dec()` take the number of interleaved channels, so
  that DLNSF8 can predict every channel separately. Buffers that do not hold
  whole frames are rejected.
- Moved per-format availability and exponent-base settings to
  `src/lodec_config.h`; all formats are enabled by default and can be
  disabled independently with CMake options.
- Changed the LNS16 dyadic base shift to 12 and applied a default `13/10`
  anchor power, giving an effective maximum magnitude of about 32797 without
  adding per-sample floating-point work.
- Serialized packed samples explicitly in little-endian byte order and reject
  invalid, overflowing, or partial-buffer lengths.
- Restructured non-verbose conversion into format-specialized bulk loops and
  gather-friendly magnitude LUTs so GCC and Clang can auto-vectorize the hot
  path. Input and output buffers are now explicitly non-overlapping.

### Fixed

- LNS16 decode reconstructed the fractional exponent with a linear
  `1 + x` approximation across the whole interval instead of `b^x`. Decode now
  uses a direct exponent LUT with one rounding operation.
- Writing stereo and other multichannel WAV files read past the sample buffer
  and failed, because the interleaved sample count was passed as a frame count.

### Added

- Saturating clamp on the decode output before narrowing to `int16_t`.
- Selectable LNS8 format with exponent base `1 + 2^-3 = 9/8`.
- LNSF8 reference format (`--format f8`): the LNS8 layout converted with
  double-precision `log()`/`exp()` and a freely configurable `LNSF8_BASE`.
- `LNSF8_OFFSET` for evaluating a `log(1 + |x|/c)` scale; disabled by default.
- DLNS8 format (`--format d8`): bit-exact integer implementation of the default
  DLNSF8 with a 96-byte constant table and no run-time initialization.
- Experimental ADLNS8 format (`--format ad8`): integer differential coding with
  base `1 + 2^-4`, no duplicate levels, and 8-bit codes that grow to 12 bits.
- Self-contained ADLNS8 blocks with an 8-byte header (`src/block.h`) and the
  `--block-size` option, 1400 bytes by default.
- Joint stereo in ADLNS8 blocks: the mean as ADLNS8 and the difference as 4-bit
  logarithmic codes with an adaptive scale, chosen automatically for each block.
- `ADLNS8_MAX_CHANNELS` option; 1 gives a smaller mono-only build.
- `lodec_enc_bound()` for sizing the lodec_enc() destination.
- Experimental differential DLNSF8 format (`--format df8`): LNSF8 coding of the
  difference from a leaky prediction of the previous reconstructed sample.
- Runtime `--format 8|d8|ad8|f8|df8|16` CLI selection from one executable.
- CI coverage for all formats in the Debug and Release executables.

## [0.0.1]

### Added

- Initial project scaffolding: CMake build producing the `lodec` executable.
- `AGENTS.md` with project, coding, and codec-engineering guidance.

[Unreleased]: https://github.com/Dmytro-K/lodec/commits/master
