---
title: Current pipeline
description: How the command-line prototype moves audio through lodec.
---

# Current pipeline

The executable in `src/main.c` is a thin experiment driver around the
conversion API and libsndfile I/O.

## Lifecycle

```text
parse --format 8|d8|ad8|ad8-b32|ad6-b32|ad6-b16|ad5-b32|f8|df8|16
    │
    ├─ reject a format not included in this build
    │
lodec_init(format)
    │
    ├─ prepare the CLI-selected format
    │
wav_read()
    │
    ├─ libsndfile converts the entire input to interleaved PCM16
    │
lodec_enc(format, channels, ...)
    │
    ├─ dispatch once to a format-specific bulk encoder
    ├─ convert magnitudes and serialize canonical bytes
    │
lodec_dec(format, channels, ...)
    │
    ├─ dispatch once to a format-specific bulk decoder
    ├─ convert exponents, apply sign, and saturate to PCM16
    │
wav_write()
    │
    └─ write the reconstructed audio with input metadata
```

For `ad8` with a nonzero block size, `lodec_block_enc()` and `lodec_block_dec()`
replace the two bulk calls and run once per block. For the scaled formats, the driver
first repeats the last frame until the input fills whole blocks, and
writes only the original length.

Errors from initialization, I/O, buffer sizing, encoding, and decoding cause
the command to fail. The driver frees its working buffers on every cleanup
path.

## Memory behavior

The current CLI reads the complete input and allocates complete packed and
decoded buffers. This is useful for a small prototype but is not a real-time or
streaming architecture.

The non-verbose conversion functions use bulk loops and do not allocate. All
tables are constant: 516 bytes shared by LNS8 and LNS16, 96 for DLNS8, 108
for ADLNS8, and 170 for the scaled ADLNS formats. `lodec_init(format)`
only prepares the logarithm of the base for LNSF8 and DLNSF8.

Verbose mode uses a scalar path because printing every conversion is an
observable per-sample side effect.

## What is not part of the pipeline

The current flow has no:

- blocks, except in the ADLNS formats;
- persisted compressed file;
- joint coding of channels, except in ADLNS8 blocks;
- prediction (except in the differential formats) or transform stage;
- entropy coding;
- bitrate control;
- streaming state;
- corruption detection.

Those choices would define the codec architecture and bitstream contract, so
they remain deliberately undecided.
