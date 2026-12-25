---
title: Current pipeline
description: How the command-line prototype moves audio through lodec.
---

# Current pipeline

The executable in `src/main.c` is a thin experiment driver around the
conversion API and libsndfile I/O.

## Lifecycle

```text
parse --format 8|d8|ad8|f8|df8|16
    │
    ├─ reject a format not included in this build
    │
lodec_init(format)
    │
    ├─ generate lookup tables for the CLI-selected format
    │
wav_read()
    │
    ├─ libsndfile converts the entire input to interleaved PCM16
    │
lodec_enc(format, channels, ...)
    │
    ├─ dispatch once to a format-specific bulk encoder
    ├─ gather packed magnitudes and serialize canonical bytes
    │
lodec_dec(format, channels, ...)
    │
    ├─ dispatch once to a format-specific bulk decoder
    ├─ gather magnitudes, apply sign, and saturate to PCM16
    │
wav_write()
    │
    └─ write the reconstructed audio with input metadata
```

For `ad8` with a nonzero block size, `lodec_block_enc()` and `lodec_block_dec()`
replace the two bulk calls and run once per block.

Errors from initialization, I/O, buffer sizing, encoding, and decoding cause
the command to fail. The driver frees its working buffers on every cleanup
path.

## Memory behavior

The current CLI reads the complete input and allocates complete packed and
decoded buffers. This is useful for a small prototype but is not a real-time or
streaming architecture.

The non-verbose conversion functions use compiler-auto-vectorizable bulk loops
and do not allocate. Each format has separate static table storage, initialized
by `lodec_init(format)`. The 32-bit encode magnitude LUT costs about 128 KiB per
enabled format; the LNS16 decode LUT costs another 128 KiB. A default build
contains all implementations, while the CLI initializes only the selected one.

Verbose mode uses a scalar path because printing every conversion is an
observable per-sample side effect.

## What is not part of the pipeline

The current flow has no:

- blocks, except in ADLNS8;
- persisted compressed file;
- joint coding of channels, except in ADLNS8 blocks;
- prediction (except in the differential formats) or transform stage;
- entropy coding;
- bitrate control;
- streaming state;
- corruption detection.

Those choices would define the codec architecture and bitstream contract, so
they remain deliberately undecided.
