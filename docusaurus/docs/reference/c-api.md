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

`lodec_format_t` selects LNS8, DLNS8, LNSF8, DLNSF8, or LNS16 at runtime. Use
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
};

typedef enum _lodec_format lodec_format_t;
```

## Format discovery

```c
bool lodec_format_available(lodec_format_t format);
unsigned lodec_format_bytes(lodec_format_t format);
```

`lodec_format_available()` reports whether the corresponding CMake option was
enabled in this build. `lodec_format_bytes()` returns one for every
8-bit format, two for LNS16, and zero for an unavailable or unknown format.

## Initialization

```c
bool lodec_init(lodec_format_t format);
```

Call `lodec_init(format)` before encoding or decoding that format. It generates
the corresponding lookup tables (LNSF8, DLNSF8, and DLNS8 have none) and returns `false` if the implementation is
not built in or its base cannot be represented safely. Initialization is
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
overlap:

```text
encoded_bytes = len * lodec_format_bytes(format)
```

The function returns `-1` when:

- initialization has not succeeded;
- a length is negative;
- `channels` is zero or `len` is not a multiple of it;
- a required pointer is null;
- the size calculation would overflow `len_t`;
- the destination is too small.

DLNS8 and DLNSF8 predict each sample from the previous one of the same channel and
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
codec, a trailing partial packed sample or frame, or an undersized output array.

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
