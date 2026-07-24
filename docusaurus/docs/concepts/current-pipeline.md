---
title: Current pipeline
description: How the command-line prototype moves audio through lodec.
---

# Current pipeline

The executable in `src/main.c` is a thin experiment driver around the
conversion API and libsndfile I/O.

## Lifecycle

```text
parse --format 8|16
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
lodec_enc(format, ...)
    │
    ├─ serialize each LNS value to a byte buffer
    │
lodec_dec(format, ...)
    │
    ├─ reconstruct and saturate each PCM16 sample
    │
wav_write()
    │
    └─ write the reconstructed audio with input metadata
```

Errors from initialization, I/O, buffer sizing, encoding, and decoding cause
the command to fail. The driver frees its working buffers on every cleanup
path.

## Memory behavior

The current CLI reads the complete input and allocates complete packed and
decoded buffers. This is useful for a small prototype but is not a real-time or
streaming architecture.

The per-sample conversion functions themselves use lookup tables and do not
allocate. Each format has separate static table storage, initialized by
`lodec_init(format)`. A default build contains both implementations, while the
CLI initializes only the selected one.

## What is not part of the pipeline

The current flow has no:

- frames or blocks;
- persisted compressed file;
- channel-aware coding;
- prediction or transform stage;
- entropy coding;
- bitrate control;
- streaming state;
- corruption detection.

Those choices would define the codec architecture and bitstream contract, so
they remain deliberately undecided.
