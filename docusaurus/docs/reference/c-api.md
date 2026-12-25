---
title: C API
description: Initialization, encoding, and decoding functions exposed by lodec.
---

# C API

The current public conversion API is declared in `src/lodec.h`. It is not yet
packaged as a separately installed library, and the API should be considered
experimental.

## Types and configuration

`src/base.h` defines the working, length, and packed types:

```c
typedef int32_t len_t;
typedef int16_t work_t;
typedef uint8_t lns8_t;
typedef uint16_t lns16_t;
```

`lodec_format_t` selects LNS8, DLNS8, ADLNS8, ADLNS8-B32, ADLNS6-B32, ADLNS6-B16, ADLNS5-B32, LNSF8, DLNSF8, or
LNS16 at runtime. Use
`lodec_format_available()` to check build availability and
`lodec_format_bytes()` to obtain the packed size.

```c
enum _lodec_format
{
    LODEC_FORMAT_LNS8 = 8,
    LODEC_FORMAT_LNS16 = 16,
    LODEC_FORMAT_LNSF8 = 0x108,  /* identifier, not a bit width */
    LODEC_FORMAT_DLNSF8 = 0x208, /* identifier, not a bit width */
    LODEC_FORMAT_DLNS8 = 0x308,  /* identifier, not a bit width */
    LODEC_FORMAT_ADLNS8 = 0x408, /* identifier, not a bit width */
    LODEC_FORMAT_ADLNS5_B32 = 0x505, /* identifier, not a bit width */
    LODEC_FORMAT_ADLNS6_B32 = 0x506, /* identifier, not a bit width */
    LODEC_FORMAT_ADLNS8_B32 = 0x508, /* identifier, not a bit width */
    LODEC_FORMAT_ADLNS6_B16 = 0x606, /* identifier, not a bit width */
};

typedef enum _lodec_format lodec_format_t;
```

## Format discovery

```c
bool lodec_format_available(lodec_format_t format);
unsigned lodec_format_bytes(lodec_format_t format);
unsigned lodec_format_block_samples(lodec_format_t format);
len_t lodec_enc_bound(lodec_format_t format, len_t len);
```

`lodec_format_available()` reports whether the corresponding CMake option was
enabled in this build. `lodec_format_bytes()` returns one for every
fixed-size 8-bit format, two for LNS16, and zero for the ADLNS formats, whose
samples do not take a constant number of whole bytes, or for an unavailable or unknown format.

`lodec_format_block_samples()` returns the number of samples of each channel that
are always encoded together: 32 for the `B32` formats, 16 for ADLNS6-B16, and one for
the other ones.

`lodec_enc_bound()` returns the destination size that `lodec_enc()` requires:
exact for fixed-size formats, 12 bits per sample for ADLNS8, and 33, 25, or 21
bytes per 32 samples for ADLNS8-B32, ADLNS6-B32, or ADLNS5-B32, and 13 bytes
per 16 samples for ADLNS6-B16. It returns `-1` when the format is unavailable,
`len` does not fill whole blocks, or the size does not fit in `len_t`.

## Initialization

```c
bool lodec_init(lodec_format_t format);
```

Call `lodec_init(format)` before encoding or decoding that format. It prepares
the logarithm of the base for LNSF8 and DLNSF8; the other formats have only
constants. It returns `false` if the implementation is not built in or its base is
invalid. Initialization is
tracked independently for each format.

## Encode

```c
len_t lodec_enc(
    lodec_format_t format,
    unsigned channels,
    const work_t *restrict arr,
    len_t len,
    uint8_t *restrict buf,
    len_t buflen,
    bool verbose
);
```

Encodes `len` PCM16 samples into canonical little-endian packed bytes. On
success, the result is the number of bytes written. `arr` and `buf` must not
overlap. For fixed-size formats:

```text
encoded_bytes = len * lodec_format_bytes(format)
```

ADLNS8 usually writes less than `lodec_enc_bound()`; pass the returned size to
`lodec_dec()`.

The function returns `-1` when:

- initialization has not succeeded;
- a length is negative;
- `channels` is zero or `len` is not a multiple of it, or does not fill
  whole blocks of a scaled ADLNS format;
- a required pointer is null;
- the size calculation would overflow `len_t`;
- the destination is smaller than `lodec_enc_bound()`;
- `channels` exceeds `ADLNS8_MAX_CHANNELS`, 64 by default, for ADLNS8.

DLNS8, DLNSF8, and the ADLNS formats predict each sample from the previous one of the same channel and
restart the prediction on every call. Decode the output of one `lodec_enc()`
call with exactly one `lodec_dec()` call and the same `channels`. The other
formats convert samples independently and only validate `channels`.

## Decode

```c
len_t lodec_dec(
    lodec_format_t format,
    unsigned channels,
    work_t *restrict arr,
    len_t arrlen,
    const uint8_t *restrict buf,
    len_t buflen,
    bool verbose
);
```

Decodes little-endian packed samples into PCM16. Reconstructed values outside
the signed 16-bit range are saturated. `arr` and `buf` must not overlap. On
success, the function returns the number of samples written.

The function returns `-1` for invalid lengths or pointers, an uninitialized
codec, a trailing partial packed sample or frame, a
malformed ADLNS data, or an undersized output array.

## ADLNS8 blocks

`src/block.h` splits audio into self-contained
[blocks](../concepts/packed-lns.md#adlns8-blocks), for example one per UDP
packet. They need no initialization.

```c
len_t lodec_block_enc(const work_t *restrict arr, len_t frames, unsigned channels,
                      uint32_t first_frame, uint8_t *restrict buf, len_t size, len_t *written);
bool lodec_block_info(const uint8_t *buf, len_t buflen, block_info_t *info);
len_t lodec_block_dec(work_t *restrict arr, len_t arrlen, const uint8_t *restrict buf, len_t buflen,
                      block_info_t *info);
```

`lodec_block_enc()` encodes as many of the given frames as fit in `size` bytes,
stores the block size in `written`, and returns the number of encoded frames:

```c
uint8_t block[LODEC_BLOCK_SIZE];
len_t position = 0;
while (position < frames)
{
    len_t written = 0;
    const len_t count =
        lodec_block_enc(&samples[(size_t)position * channels], frames - position, channels,
                        (uint32_t)position, block, (len_t)sizeof(block), &written);
    if (0 > count)
    {
        return -1;
    }

    /* Send written bytes of the block. */
    position += count;
}
```

`lodec_block_info()` reads the header, which gives the output size needed by
`lodec_block_dec()`, and the channel mode. `lodec_block_enc()` chooses the mode
itself. `lodec_block_dec()` returns the number of decoded frames. A block
must be passed with its exact size.

## Minimal flow

```c
lodec_format_t format = LODEC_FORMAT_LNS16;
if ((false == lodec_format_available(format)) ||
    (false == lodec_init(format)))
{
    return -1;
}

uint8_t packed[SAMPLE_COUNT * LODEC_LNS16_BYTES];
work_t decoded[SAMPLE_COUNT];

const len_t encoded =
    lodec_enc(format, 1u, input, SAMPLE_COUNT, packed, (len_t)sizeof(packed), false);
if (0 > encoded)
{
    return -1;
}

const len_t samples =
    lodec_dec(format, 1u, decoded, SAMPLE_COUNT, packed, encoded, false);
if (0 > samples)
{
    return -1;
}
```

Production callers should also choose a clear owner for all buffers and check
every size conversion before allocation.
