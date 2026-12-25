---
title: Getting started
description: Build lodec, run an audio round trip, and select an LNS format.
---

# Getting started

## Prerequisites

To build the C executable you need:

- a C23-capable C compiler
- CMake 4.2.3 or newer
- libsndfile development files
- pkg-config when CMake cannot find a `SndFile::sndfile` package target

The exact package names depend on your operating system.

## Build lodec

From the repository root, configure and build the default Debug configuration:

```bash
cmake -S . -B build/Debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/Debug --parallel
```

The default build contains LNS8, DLNS8, ADLNS8, ADLNS8-B32, ADLNS6-B32, ADLNS6-B16, ADLNS5-B32, LNSF8,
DLNSF8, and LNS16.

## Run a round trip

Pass an input audio file and an output path:

```bash
./build/Debug/lodec --format 16 INPUT.wav OUTPUT.wav
```

For example, using a tracked sample:

```bash
./build/Debug/lodec \
  --format 16 \
  samples/gs-16b-1c-48000hz-01s.wav \
  build/Debug/roundtrip.wav
```

libsndfile converts input samples to signed 16-bit PCM. lodec packs every
sample, unpacks it immediately, and asks libsndfile to write the reconstructed
audio using the input stream metadata.

## Select a packed format

Select the packed format for each invocation:

```bash
./build/Debug/lodec --format 8 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format d8 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format ad8 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format ad8-b32 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format ad6-b32 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format ad6-b16 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format ad5-b32 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format f8 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format df8 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format 16 INPUT.wav OUTPUT.wav
```

`f8` is the slow double-precision reference version of `8`. `df8` is an
experimental differential variant of `f8`, and `d8` is its integer version.
`ad8` is an experimental integer variant with 8-bit and 12-bit codes, split into
blocks of at most `--block-size` bytes (1400 by default). `ad8-b32`, `ad6-b32`, and
`ad5-b32` have 8-bit, 6-bit, and 5-bit codes with a common scale for every 32 samples;
`ad6-b16` is `ad6-b32` with a scale for every 16 samples.

All implementations are included by default. An unused implementation can be
removed at configure time:

```bash
cmake -S . -B build/lns16-only \
  -DLODEC_ENABLE_LNS8=OFF \
  -DLODEC_ENABLE_DLNS8=OFF \
  -DLODEC_ENABLE_ADLNS8=OFF \
  -DLODEC_ENABLE_ADLNS_SCALED=OFF \
  -DLODEC_ENABLE_LNSF8=OFF \
  -DLODEC_ENABLE_DLNSF8=OFF \
  -DLODEC_ENABLE_LNS16=ON
```

The options are independent:

| Build | `LODEC_ENABLE_LNS8` | `LODEC_ENABLE_DLNS8` | `LODEC_ENABLE_ADLNS8` | `LODEC_ENABLE_ADLNS_SCALED` | `LODEC_ENABLE_LNSF8` | `LODEC_ENABLE_DLNSF8` | `LODEC_ENABLE_LNS16` |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Default, all formats | `ON` | `ON` | `ON` | `ON` | `ON` | `ON` | `ON` |
| LNS8 only | `ON` | `OFF` | `OFF` | `OFF` | `OFF` | `OFF` | `OFF` |
| DLNS8 only | `OFF` | `ON` | `OFF` | `OFF` | `OFF` | `OFF` | `OFF` |
| ADLNS8 only | `OFF` | `OFF` | `ON` | `OFF` | `OFF` | `OFF` | `OFF` |
| Scaled ADLNS only | `OFF` | `OFF` | `OFF` | `ON` | `OFF` | `OFF` | `OFF` |
| LNSF8 only | `OFF` | `OFF` | `OFF` | `OFF` | `ON` | `OFF` | `OFF` |
| DLNSF8 only | `OFF` | `OFF` | `OFF` | `OFF` | `OFF` | `ON` | `OFF` |
| LNS16 only | `OFF` | `OFF` | `OFF` | `OFF` | `OFF` | `OFF` | `ON` |

At least one format must remain enabled. The CLI still requires `--format`
in a single-format build and reports an error if that format was not included.

Use a separate build directory when changing the enabled format set:

```bash
cmake -S . -B build/lns8-only \
  -DLODEC_ENABLE_LNS8=ON \
  -DLODEC_ENABLE_DLNS8=OFF \
  -DLODEC_ENABLE_ADLNS8=OFF \
  -DLODEC_ENABLE_ADLNS_SCALED=OFF \
  -DLODEC_ENABLE_LNSF8=OFF \
  -DLODEC_ENABLE_DLNSF8=OFF \
  -DLODEC_ENABLE_LNS16=OFF
cmake --build build/lns8-only --parallel
./build/lns8-only/lodec --format 8 INPUT.wav OUTPUT.wav
```

## Build the documentation

The documentation requires Node.js 20 or newer and pnpm:

```bash
cd docusaurus
pnpm install
pnpm start
```

The development server listens on `http://localhost:51275`. To verify
the static production output:

```bash
pnpm build
pnpm serve
```

The generated static site is written to `docusaurus/build/` relative to the
repository root.
