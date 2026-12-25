---
id: overview
title: Overview
description: What lodec implements today and where the experiment is headed.
---

# lodec overview

`lodec` is an early prototype of a **low-complexity, logarithm-based audio
codec**, written in C23. The code currently converts signed 16-bit PCM samples
to a runtime-selected packed logarithmic number system (LNS) format and back
again.

:::caution Prototype scope

lodec does not yet define a complete audio bitstream, frame format, production
encoder, or production decoder. The current packed buffer has no header,
version, sample rate, channel count, or format identifier.

:::

## What is implemented

- LNS16 and LNS8 sample representations
- LNSF8, a reference LNS8 converter using double-precision `log()`/`exp()`
- DLNS8, an integer differential format with a 96-byte table
- ADLNS8, an experimental variant with 8-bit and 12-bit codes, split into
  self-contained blocks with optional joint stereo
- ADLNS8-B32, ADLNS6-B32, ADLNS5-B32, and ADLNS6-B16, experimental variants with a
  common scale for every 32 or 16 samples
- DLNSF8, an experimental differential variant of LNSF8
- small constant lookup tables
- per-sample PCM-to-LNS and LNS-to-PCM conversion
- canonical little-endian serialization of packed samples
- a command-line round trip from an input audio file to an output audio file,
  using libsndfile for I/O
- independent CMake options for every format, with all enabled by default
- runtime format selection through `--format 8|d8|ad8|ad8-b32|ad6-b32|ad6-b16|ad5-b32|f8|df8|16`

## Current data flow

```text
audio file
    │  libsndfile reads interleaved signed PCM16
    ▼
work_t[]  ── lodec_enc(format, ...) ──▶  packed LNS bytes
    ▲                                      │
    └────── lodec_dec(format, ...) ─────────┘
    │  libsndfile writes the reconstructed PCM
    ▼
output audio file
```

The command-line program keeps the packed bytes only in memory. It immediately
decodes them with the same selected format and writes the reconstructed samples
to the output file. The packed buffer does not carry a format identifier.

## Design direction

The experiment prioritizes a compact steady-state conversion path. The
integer formats use small constant tables; encoding and decoding rely on integer
operations and table reads.

That foundation is intentionally smaller than a full codec. Framing, metadata,
rate control, entropy coding, error resilience, reference vectors, and a stable
bitstream contract remain future design work.

## Continue reading

- [Build and run the prototype](getting-started.md)
- [Understand the packed LNS formats](concepts/packed-lns.md)
- [Use the C API](reference/c-api.md)
