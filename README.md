# lodec

`lodec` is an early prototype of a low-complexity, logarithm-based audio codec.
It currently round-trips signed 16-bit PCM samples through a runtime-selected
logarithmic sample format; it does not yet define a complete audio
bitstream, encoder, or decoder.

## Packed LNS configuration

All formats are built by default. The integer formats have fixed exponent bases;
the bases of the double-precision ones live in
[`src/lodec_config.h`](src/lodec_config.h). CMake controls whether each
implementation is included:

| Format | CLI selector | CMake option | Effective exponent base |
| --- | --- | --- | --- |
| LNS16 | `--format 16` | `LODEC_ENABLE_LNS16` | `(1 + 2^-12)^(13/10)` |
| LNS8 | `--format 8` | `LODEC_ENABLE_LNS8` | `1 + 2^-3 = 9/8` |
| LNSF8 | `--format f8` | `LODEC_ENABLE_LNSF8` | same as LNS8 (`LNSF8_BASE`) |
| DLNS8 | `--format d8` | `LODEC_ENABLE_DLNS8` | `1 + 2^-3 = 9/8` |
| ADLNS8 (experimental) | `--format ad8` | `LODEC_ENABLE_ADLNS8` | `1 + 2^-4 = 17/16` |
| ADLNS8-B32 (experimental) | `--format ad8-b32` | `LODEC_ENABLE_ADLNS_SCALED` | `1 + 2^-6 = 65/64` |
| ADLNS6-B32 (experimental) | `--format ad6-b32` | `LODEC_ENABLE_ADLNS_SCALED` | `1 + 2^-4 = 17/16` |
| ADLNS6-B16 (experimental) | `--format ad6-b16` | `LODEC_ENABLE_ADLNS_SCALED` | `1 + 2^-4 = 17/16` |
| ADLNS5-B32 (experimental) | `--format ad5-b32` | `LODEC_ENABLE_ADLNS_SCALED` | `1 + 2^-3 = 9/8` |
| DLNSF8 (experimental) | `--format df8` | `LODEC_ENABLE_DLNSF8` | `1 + 2^-3 = 9/8` (`DLNSF8_BASE`) |

One bit stores the sign. Stored exponent zero is reserved for linear zero; all
other codes store the unbiased exponent plus one. LNS16 uses 15 exponent bits;
LNS8 uses 7.

LNSF8 is a reference converter for evaluating the 8-bit concept: it has the
LNS8 layout but calls the double-precision `log()` and `exp()` for every sample
instead of using LUTs. `LNSF8_BASE` accepts any double greater than one, for
example `-DCMAKE_C_FLAGS=-DLNSF8_BASE=1.086`.

`LNSF8_OFFSET` (default `0`, disabled) sets `c` in `log(1 + |x|/c)`, making the
scale nearly linear below `c`. The base is not adjusted automatically; to use
all 127 codes, also set `LNSF8_BASE` to `(1 + 32768/c)^(1/127)`, for example
`-DCMAKE_C_FLAGS="-DLNSF8_OFFSET=256 -DLNSF8_BASE=1.039"`.

DLNSF8 is an experimental differential variant, also using double-precision
math. It packs the difference between each sample and a prediction,
`y - round(y / 16)`, where `y` is the previous *reconstructed* sample:

- samples of a channel depend on each other, so one encoded block must be decoded whole and
  the conversion loop cannot be vectorized;
- each interleaved channel is predicted separately, so `lodec_enc()` and
  `lodec_dec()` need the same channel count;
- `DLNSF8_BASE` can be lowered for finer steps, but below about `1.092` the
  largest sample-to-sample jumps are clamped.

DLNS8 is the integer implementation of DLNSF8. It has one constant table of 24
32-bit entries (96 bytes), every fourth power of 9/8; the powers between them
are computed as `x + (x >> 3)`. With the default DLNSF8 settings both formats
produce identical bytes and samples.

ADLNS8 is an experimental integer variant with finer levels and variable-length
codes: 8 bits per sample, or 12 bits for a large prediction error. It uses a
108-byte constant table, and its base is fixed. The CLI prints the resulting bits
per sample. Because the size varies, samples cannot be addressed directly.

ADLNS8 audio is split into self-contained blocks of at most 1400 bytes, so that
each fits in one UDP packet without jumbo frames. Blocks can be decoded in any
order, and a lost or corrupted one does not affect the others. Set another limit
with `--block-size BYTES` or the `LODEC_BLOCK_SIZE` macro; `--block-size 0` uses
one stream without blocks. The block layout is unstable.

Stereo blocks store the mean of the channels as ADLNS8 and their difference as
4-bit logarithmic codes, 12 bits per frame instead of 16. A block codes the
channels separately when that would be too inaccurate for either of them;
`LODEC_BLOCK_JOINT_SNR_BITS` sets the limit, and 0 disables joint stereo.

For a mono-only build, add `-DADLNS8_MAX_CHANNELS=1u` to the C flags. It leaves
out joint stereo, shrinks the table to 76 bytes, and lowers the encoder stack
usage. The mono data stays the same.

ADLNS8-B32, ADLNS6-B32, and ADLNS5-B32 are experimental variants with 8-bit, 6-bit,
and 5-bit codes. Every 32 samples of a channel form a block of a constant size, 33,
25, or 21 bytes: one byte with a common scale and 32 codes. The scale is a base-2
logarithm, so applying it is a shift. The three tables take 170 bytes together.
ADLNS6-B16 is ADLNS6-B32 with 16 samples, 13 bytes, in a block. There are no
packets or other headers, and `lodec_enc()` accepts only whole blocks; the CLI
repeats the last frame to fill the final one.

Disable an unused implementation for a smaller binary:

```sh
cmake -S . -B build/lns16-only \
  -DLODEC_ENABLE_LNS8=OFF \
  -DLODEC_ENABLE_DLNS8=OFF \
  -DLODEC_ENABLE_ADLNS8=OFF \
  -DLODEC_ENABLE_ADLNS_SCALED=OFF \
  -DLODEC_ENABLE_LNSF8=OFF \
  -DLODEC_ENABLE_DLNSF8=OFF \
  -DLODEC_ENABLE_LNS16=ON
cmake --build build/lns16-only --parallel
```

LNS8 and LNS16 share two constant tables, 516 bytes together: `log2` and `2^x`
with linear interpolation. The tables do not depend on the base: each format
only has two constant multipliers. `tools/make_tables.py` generates the tables
and multipliers of LNS8, LNS16, ADLNS8, and scaled ADLNS.

Packed samples are serialized in little-endian order. The raw byte buffer has
no header, format version, width, or base identifier, so encoder and decoder
must explicitly select the same format. LNS8, LNS16, DLNS8, and all
ADLNS formats use only integers and constants, so their results do not depend on the platform math
library or compiler flags. LNSF8 and DLNSF8 have no such guarantee.

The input and output buffers passed to `lodec_enc()` or `lodec_dec()` must not
overlap. The non-verbose path dispatches the runtime format once and uses a
format-specialized bulk loop. Verbose conversion remains scalar because each
sample is printed.

## Quality

Each cell is the signal-to-noise ratio in dB and the
[Zimtohrli](https://github.com/google/zimtohrli) score, from 1 (bad) to 5 (no
audible difference). Linear PCM, rounded without dither, is there for comparison.

| Format | Bits per sample | Mono | Mono, 30 dB quieter | Stereo |
| --- | ---: | ---: | ---: | ---: |
| PCM, 16 bits | 16 | exact | exact | exact |
| LNS16 | 16 | 80.4 / 5.00 | exact | 80.4 / 5.00 |
| PCM, 12 bits | 12 | 59.1 / 4.95 | 29.5 / 4.57 | 59.4 / 4.95 |
| ADLNS8-B32 | 8.25 | 64.2 / 5.00 | 70.2 / 5.00 | 62.3 / 5.00 |
| ADLNS8, mono | 8.05 | 54.9 / 5.00 | 55.0 / 5.00 | – |
| PCM, 8 bits | 8 | 35.3 / 3.68 | 6.8 / 2.00 | 35.7 / 3.89 |
| LNS8, LNSF8 | 8 | 29.4 / 4.05 | 29.3 / 4.57 | 29.4 / 4.20 |
| DLNS8, DLNSF8 | 8 | 49.1 / 4.98 | 48.5 / 5.00 | 47.5 / 4.98 |
| ADLNS6-B16 | 6.5 | 52.8 / 4.99 | 53.2 / 5.00 | 50.9 / 4.99 |
| ADLNS6-B32 | 6.25 | 52.0 / 4.99 | 52.4 / 5.00 | 50.0 / 4.99 |
| ADLNS8, joint stereo | 6.10 | – | – | 40.3 / 4.95 |
| PCM, 6 bits | 6 | 23.5 / 2.77 | 0.2 / 2.02 | 23.9 / 2.91 |
| ADLNS5-B32 | 5.25 | 45.5 / 4.97 | 45.2 / 5.00 | 43.5 / 4.97 |

The signals are `samples/gs-16b-1c-48000hz.wav`, the same file 30 dB quieter, and
`samples/gs-16b-2c-48000hz.wav`, with default settings. This is one piece of music
and no listening test, so expect other results for other material. In particular,
the differential formats lose accuracy when the signal has strong high frequencies.

## LNS16 base range

With the literal dyadic base `1 + 2^-12`, the largest LNS16 exponent represents
only about `2976.60`. That cannot cover signed 16-bit PCM. LNS16 therefore
applies a rational power to it:

```text
b16 = (1 + 2^-12)^(13/10) = 1.0003173944347437...
b16^32766 = 32797.12...
```

This covers `1 << 15` while preserving zero extra arithmetic in the per-sample
path: the rational power is folded into the constant multipliers.

For an exact `32768` endpoint, the required power is:

```text
r = 15*ln(2) / (32766*ln(1 + 2^-12))
  = 1.2998889448193653...
```

Thus the exact effective base is also `2^(15/32766)`. The simple `13/10`
approximation overshoots the target by about `0.089%`. Non-base-2 LNS designs
and the effect of base choice on error distribution are discussed in
[Low precision logarithmic number systems: Beyond base-2](https://arxiv.org/abs/2102.06681).

## Build

The default build includes all formats. Select one for each invocation:

```sh
cmake -S . -B build/Debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/Debug --parallel
./build/Debug/lodec --format 16 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format 8 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format d8 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format ad8 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format ad8-b32 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format ad6-b32 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format ad6-b16 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format ad5-b32 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format f8 INPUT.wav OUTPUT.wav
./build/Debug/lodec --format df8 INPUT.wav OUTPUT.wav
```

## Documentation

The documentation site is built with Docusaurus and managed with pnpm. Node.js
20 or newer is required.

```sh
cd docusaurus
pnpm install
pnpm start
```

The development site is available at `http://localhost:51275`. Create and check
the production build with:

```sh
pnpm build
pnpm serve
```

## License

The source code is available under the [BSD 2-Clause License](LICENSE).

The audio files in [`samples/`](samples/README.md) are not part of it. They are
modified versions of "Galway" by Kevin MacLeod
([incompetech.com](https://incompetech.com)), licensed under
[Creative Commons Attribution 4.0](https://creativecommons.org/licenses/by/4.0/).
