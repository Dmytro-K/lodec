---
title: Packed LNS formats
description: The current LNS8 and LNS16 sample layouts and base configuration.
---

# Packed LNS formats

lodec represents each non-zero sample as a sign and a quantized logarithmic
exponent. All formats are included by default and selected for each conversion
at runtime.

| Format | CLI selector | CMake option | Bytes/sample | Sign | Stored exponent | Effective base |
| --- | --- | --- | ---: | ---: | ---: | --- |
| LNS16 | `--format 16` | `LODEC_ENABLE_LNS16` | 2 | 1 bit | 15 bits | `(1 + 2^-12)^(13/10)` |
| LNS8 | `--format 8` | `LODEC_ENABLE_LNS8` | 1 | 1 bit | 7 bits | `1 + 2^-3 = 9/8` |
| LNSF8 | `--format f8` | `LODEC_ENABLE_LNSF8` | 1 | 1 bit | 7 bits | `LNSF8_BASE`, by default the LNS8 base |
| DLNS8 | `--format d8` | `LODEC_ENABLE_DLNS8` | 1 | 1 bit | 7 bits | `1 + 2^-3 = 9/8` |
| ADLNS8 (experimental) | `--format ad8` | `LODEC_ENABLE_ADLNS8` | 1 or 1.5 | 1 bit | variable | `1 + 2^-4 = 17/16` |
| DLNSF8 (experimental) | `--format df8` | `LODEC_ENABLE_DLNSF8` | 1 | 1 bit | 7 bits | `DLNSF8_BASE`, `1 + 2^-3 = 9/8` |

LNSF8 is a reference converter with the LNS8 layout. It evaluates
double-precision `log()` and `exp()` for every sample, so the encoding and
decoding tables described below apply only to LNS8 and LNS16. Use it to test the
format, including arbitrary bases, without lookup-table error.

A positive `LNSF8_OFFSET` replaces the logarithm of `|x|` with
`log(1 + |x|/c)`, where `c` is the offset in PCM16 units. The stored exponent is
then the rounded logarithm itself, without the plus-one bias described below.
The base stays independent of the offset.

## Differential DLNSF8

DLNSF8 stores the logarithm of a prediction error instead of the sample:

```text
prediction = y - round(y / 16)          y = previous reconstructed sample
code       = quantize(x - prediction)
y          = saturate(prediction + dequantize(code))
```

The encoder runs the same reconstruction as the decoder, so quantization errors
do not accumulate. The leak of 1/16 per sample lets the decoder recover from a
corrupted code. `DLNSF8_PREDICTOR_SHIFT` changes the leak.

The prediction is sequential, starts from zero in every encode or decode call,
and runs separately for each interleaved channel. The default base covers every
possible prediction error; below about 1.092 the largest errors are clamped.

## Integer DLNS8

DLNS8 computes the same result as DLNSF8 with its default base and predictor,
but uses only 32-bit integers. The base 9/8 makes the next power a shift and an
addition, so the constant table stores just every fourth one in Q17.15:

```text
level_lut[i] = round((9/8)^(4 * i) * 2^15)      i = 0 .. 23
next(x)      = x + (x >> 3)
```

- **Decoding** reads `level_lut[exponent / 4]`, applies `next()` up to three
  times, and rounds.
- **Encoding** scales the error by `sqrt(9/8)`, which turns rounding to the
  nearest exponent into rounding down, finds the largest table entry that is not
  greater with five comparisons, and applies `next()` while it still fits.

The table takes 96 bytes, is shared by both directions, and needs no
initialization or floating-point math, so the result is the same on every
platform.

## Variable-length ADLNS8

ADLNS8 uses the same prediction with a finer base, `1 + 2^-k`, where `k` is
`ADLNS8_BASE_SHIFT` (3 through 6, 4 by default). It numbers only distinct
magnitudes:

```text
level(n) = n                              for n <= 2^k
level(n) = 2^k * (1 + 2^-k)^(n - 2^k)     for n >  2^k
```

The encoder picks the nearest level. A code starts with a sign bit and seven
more bits. Their largest values are prefixes, each followed by four extra bits:

```text
n <  direct:  sign | n                                    8 bits
n >= direct:  sign | direct + (n - direct) / 16           12 bits
              then (n - direct) % 16
```

| `k` | Direct levels | Largest 8-bit magnitude | Table |
| ---: | ---: | ---: | ---: |
| 4 | 125 | 11160 | 108 bytes |
| 5 | 116 | 411 | 208 bytes |
| 6 | 100 | 110 | 412 bytes |

With `k = 3` every code takes 8 bits. Codes are packed as 4-bit units, the low
half of each byte first, and an odd block ends with a zero unit. The table holds
every eighth logarithmic level, including the ones below `2^k` used by joint
stereo, and is generated with integers by
`lodec_init()`; the levels between them are computed as `x + (x >> k)`.

Samples have no fixed position in the data, and a corrupted code can shift the
boundaries of all codes after it. The decoder rejects data with unknown levels,
a truncated code, nonzero padding, or an incomplete frame.

### ADLNS8 blocks

`lodec_block_enc()` splits the audio into self-contained blocks. The limit is a
number of bytes, not a duration: each block takes as many whole frames as fit.
All multi-byte fields are little-endian.

| Bytes | Content |
| --- | --- |
| 0 | bits 4-7: layout version, 1; bits 0-3: channel mode, 0 for separate channels, 1 for joint stereo |
| 1 | bits 6-7: `ADLNS8_BASE_SHIFT - 3`; bits 0-5: number of channels minus one |
| 2-3 | number of frames |
| 4-7 | position of the first frame in the stream, modulo 2^32 |
| 8... | mode 0: first frame as PCM16, then ADLNS8 codes of the other frames |
| 8... | mode 1: first frame as PCM16, one byte with the first scale, then the codes |

The PCM16 frame makes the block independent and removes the start-up error of
the prediction. The frame position lets a receiver detect lost and reordered
blocks.

The default limit of 1400 bytes leaves room for IP, UDP, and tunnel headers in a
1500-byte Ethernet frame. At 48 kHz it holds 29 ms of mono, 14 ms of stereo with
separate channels, or 19 ms of joint stereo when all ADLNS8 codes take 8 bits. A smaller limit shortens the gap after a loss but
spends more on headers.

A block does not contain its own size, the sample rate, the predictor shift, or a
checksum: the transport must provide the first two, both sides must be built with
the same `ADLNS8_PREDICTOR_SHIFT`, and some corrupted blocks decode to wrong
samples. The decoder does not conceal lost blocks. The layout is unstable.

### Joint stereo

In mode 1, every frame stores two values:

```text
difference = left - right
mean       = right + floor(difference / 2)
```

Both are predicted like any other ADLNS8 channel. The error of the mean takes an
ordinary ADLNS8 code. The error of the difference follows it as a 4-bit code: a
sign in bit 3 and a number `c` from 0 through 7. Its magnitude is a pure power of
the same base:

```text
magnitude = round(2^k * (1 + 2^-k)^n)
n         = 2^(k - 3) * (scale + 3 * c) - 3 * 2^(k - 2) * (k + 1)
```

The exponent `n` may be negative, so small magnitudes stay logarithmic and the
smallest one rounds to zero. Neighboring codes differ 1.44 times, about 3 dB, for
`k = 4`. The encoder rounds the logarithm of the error to the nearest code.

Eight codes cover only a part of the range, so `scale` follows the signal. After
every code it changes as follows and is limited to 0 through 81:

| `c` | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Change of `scale` | -1 | -1 | -1 | -1 | 0 | +1 | +3 | +6 |

The decoder repeats these changes, so only the first scale of a block is stored.

The error of the difference reaches both channels. The encoder therefore checks
every block and codes the channels separately when either channel would have a
signal-to-error ratio below `2^LODEC_BLOCK_JOINT_SNR_BITS`, about 30 dB by
default, unless its RMS error is at most half a PCM16 step. A quiet channel next
to a loud one is the typical case.

`ADLNS8_MAX_CHANNELS` limits the number of channels, 64 by default. With 1, joint
stereo and the table entries below `2^k` are not built: the table takes 76, 136,
or 244 bytes for `k` of 4, 5, or 6. Mono blocks stay the same, and blocks with
more channels are rejected.

## Zero and sign

The most significant bit stores the sign. A stored exponent of zero represents
linear zero. This means both the all-zero value and the otherwise reserved
sign-only value decode to zero.

For non-zero samples, the stored exponent is the unbiased exponent plus one:

```text
stored_exponent = quantized_logarithmic_exponent + 1
```

This offset leaves exponent zero available for silence.

## Encoding

During initialization, each format evaluates the logarithmic conversion for
every possible PCM16 magnitude:

1. finds the magnitude's most significant set bit;
2. normalizes the remaining mantissa;
3. reads logarithmic contributions from generated lookup tables;
4. rounds and clamps the exponent;
5. stores the positive packed result in a 32-bit lookup entry.

The non-verbose hot path then needs only magnitude/sign extraction, one
gather-friendly lookup, sign insertion, and fixed-width byte stores. Keeping
the LUT entries 32 bits wide costs about 128 KiB per format but allows GCC and
Clang to auto-vectorize the bulk encoder on gather-capable targets.

The logarithm tables use more fractional precision for LNS16 than for LNS8.
The LNS8 and LNS16 table sets are present in a default build. Disabling a format's CMake
option removes its implementation and table storage.

## Decoding

Each possible stored exponent has a direct lookup-table entry containing its
rounded linear magnitude, including a safe entry for stored exponent zero. The
bulk decoder reads that value, applies the sign, and uses the asymmetric PCM16
limits `+32767` and `-32768`.

Tables for the selected format are generated with the platform math library
during `lodec_init(format)`. Initializing one format does not initialize the
other. Consequently, the project does not yet promise bit-exact results across
platforms.

## Byte order and missing metadata

Packed values are serialized in canonical little-endian order. The byte buffer
itself does **not** identify its format:

- no magic number or version;
- no LNS width or base parameters;
- no sample rate or channel count;
- no framing or end-of-stream marker.

An encoder and decoder must therefore select the same runtime format, initialize
that format, and use matching base configuration. Treat the current
representation as an experimental in-memory sample format, not a stable audio
file format.

## LNS16 range

The dyadic anchor `1 + 2^-12` alone cannot cover the complete PCM16 magnitude
range with 15 exponent bits. lodec applies the rational power `13/10`:

```text
b16 = (1 + 2^-12)^(13/10)
b16^32766 ≈ 32797.12
```

The slight overshoot covers a magnitude of 32768. The rational power is folded
into table generation, so it does not add arithmetic to each sample conversion.

The defaults live in `src/lodec_config.h`:

```c
#define LODEC_ENABLE_LNS8 1
#define LODEC_ENABLE_DLNS8 1
#define LODEC_ENABLE_ADLNS8 1
#define LODEC_ENABLE_LNSF8 1
#define LODEC_ENABLE_DLNSF8 1
#define LODEC_ENABLE_LNS16 1
#define LNS16_BASE_SHIFT 12u
#define LNS16_BASE_POWER_NUMERATOR 13u
#define LNS16_BASE_POWER_DENOMINATOR 10u
#define LNS8_BASE_SHIFT 3u
#define LNSF8_BASE (1.0 + (1.0 / (double)(1u << LNS8_BASE_SHIFT)))
#define LNSF8_OFFSET 0.0
#define DLNSF8_BASE (1.0 + (1.0 / (1 << 3)))
#define DLNS8_PREDICTOR_SHIFT 4
#define ADLNS8_BASE_SHIFT 4u
#define ADLNS8_MAX_CHANNELS 64u
#define ADLNS8_PREDICTOR_SHIFT DLNS8_PREDICTOR_SHIFT
#define LODEC_BLOCK_SIZE 1400
#define LODEC_BLOCK_JOINT_SNR_BITS 10u
#define DLNSF8_PREDICTOR_SHIFT DLNS8_PREDICTOR_SHIFT
```

The CMake options set the `LODEC_ENABLE_*` macros for normal
project builds. The remaining macros define each format's layout and numerical
base independently; changing the LNS16 base does not change LNS8.
