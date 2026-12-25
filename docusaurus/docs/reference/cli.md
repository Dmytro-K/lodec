---
title: Command line
description: Current lodec command-line usage and behavior.
---

# Command-line reference

## Synopsis

```text
lodec --format 8|d8|ad8|ad8-b32|ad6-b32|ad6-b16|ad5-b32|f8|df8|16 [--block-size BYTES] [--verbose] INPUT OUTPUT
```

`--format`, `INPUT`, and `OUTPUT` are required.

```bash
./build/Debug/lodec --format 8 input.wav output-lns8.wav
./build/Debug/lodec --format 16 input.wav output.wav
```

## Options

### `--verbose`

Enables per-sample conversion output. For `ad8` with blocks, it prints the
position, number of frames, size, and channel mode of every block instead.

### `--format 8|d8|ad8|ad8-b32|ad6-b32|ad6-b16|ad5-b32|f8|df8|16`

Selects the packed LNS implementation for this invocation. The command fails
when the option is missing, repeated, has any other value, or requests an
implementation disabled at CMake configure time.

With `ad8`, the command also prints the average number of bits per sample,
including block headers, and the number of joint stereo blocks. With `ad8-b32`,
`ad6-b32`, and `ad5-b32`, the average is always 8.25, 6.25, and 5.25, and with `ad6-b16`, 6.5.

### `--block-size BYTES`

Sets the largest [ADLNS8 block](../concepts/packed-lns.md#adlns8-blocks),
including its 8-byte header. The default is 1400, or the `LODEC_BLOCK_SIZE`
macro. With `0`, the whole input is one stream without blocks. The option is
valid only with `--format ad8`, and the command fails when a block cannot hold
one frame.

The short forms are `-v`, `-b BYTES`, and `-f 8|d8|ad8|ad8-b32|ad6-b32|ad6-b16|ad5-b32|f8|df8|16`.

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
