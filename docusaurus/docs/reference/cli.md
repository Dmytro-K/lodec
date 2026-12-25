---
title: Command line
description: Current lodec command-line usage and behavior.
---

# Command-line reference

## Synopsis

```text
lodec --format 8|d8|f8|df8|16 [--verbose] INPUT OUTPUT
```

`--format`, `INPUT`, and `OUTPUT` are required.

```bash
./build/Debug/lodec --format 8 input.wav output-lns8.wav
./build/Debug/lodec --format 16 input.wav output.wav
```

## Options

### `--verbose`

Enables per-sample conversion output.

### `--format 8|d8|f8|df8|16`

Selects the packed LNS implementation for this invocation. The command fails
when the option is missing, repeated, has any other value, or requests an
implementation disabled at CMake configure time.

The short forms are `-v` and `-f 8|d8|f8|df8|16`.

The selected format controls the lookup tables, the converter, and the packed
buffer size. It does not change the PCM sample type read from or written to the
audio files.

## Input and output

libsndfile handles file parsing and writing. Input audio is converted to
interleaved signed PCM16 working samples. Mono and multichannel files are
supported. The output uses the metadata and file
format information obtained from the input.

The executable does not write the packed LNS bytes to `OUTPUT`; it writes the
PCM result after an in-memory encode/decode round trip.

## Exit status

The command returns success only when initialization, input reading, buffer
allocation, encoding, decoding, and output writing all succeed. Error messages
are written to standard error by the failing stage.
