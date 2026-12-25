# AGENTS.md

Guidance for AI agents working on **lodec**. Read it before making changes.

## Project

lodec is a **low-complexity, logarithm-based audio codec** written in C. It is an
early prototype: it converts signed 16-bit PCM to a packed logarithmic format and
back. There is no file or stream format yet, and all formats may still change.

- **Name:** lodec, short for "low-complexity logarithm-based audio codec".
- **Language:** C, targeting **C23** (`CMAKE_C_STANDARD 23`, extensions on).
  This is a C project — not C++, not Qt.
- **Goals:** speed, a cheap FPGA implementation, and small tables. Prefer shifts,
  additions, and small constant tables; keep formats simple, without fat headers
  or options nobody asked for.
- **Build system:** plain CMake, one executable `lodec`. There is no library
  target. Dependencies: libsndfile and the `lib/getopt-plus` submodule.
- **No test suite or ctest wiring exists yet.** Do not reference them as if they
  do.

### Formats

`--format` selects one at runtime, and a `LODEC_ENABLE_*` CMake option includes
each implementation. `README.md` has the bases and details.

| Selector | Samples | Math |
| --- | --- | --- |
| `16`, `8` | independent, 16 or 8 bits | integer, shared tables |
| `f8` | independent, 8 bits | `double`, the reference for `8` |
| `d8` | prediction errors, 8 bits | integer |
| `df8` | prediction errors, 8 bits | `double`, the reference for `d8` |
| `ad8` | prediction errors, 8 or 12 bits, in self-contained packets | integer |
| `ad8-b32`, `ad6-b32`, `ad6-b16`, `ad5-b32` | prediction errors with one scale byte per block | integer |

In `adN-bM`, N is the code size in bits and M is the number of samples of one
channel in a block.

### Layout

| Path | Contents |
| --- | --- |
| `src/lodec.[ch]` | public API: checks arguments and dispatches by format |
| `src/lns8.[ch]`, `src/lns16.[ch]`, `src/lns_math.[ch]` | LNS8 and LNS16 with their shared `log2` and `2^x` tables |
| `src/lnsf8.[ch]`, `src/dlnsf8.[ch]` | `double` reference formats |
| `src/dlns8.[ch]`, `src/adlns8.[ch]`, `src/adlns_scaled.[ch]` | integer differential formats |
| `src/dpcm.h` | shared prediction helpers |
| `src/block.[ch]` | ADLNS8 packets of at most `LODEC_BLOCK_SIZE` bytes |
| `src/lodec_config.h` | compile-time settings and their checks |
| `src/main.c`, `src/io.[ch]` | CLI round trip and WAV files |
| `tools/make_tables.py` | generates the constant tables |
| `docusaurus/docs/` | user and format documentation |
| `samples/` | test audio, CC BY 4.0; see `samples/README.md` |

## Communication

- Make surgical, minimal changes: touch only what the task requires; keep
  implementations compact.
- Do not describe planned code as if it existed. If something does not exist,
  say so.
- Ask before large architectural commitments (codec/bitstream format, module
  layout, dependencies, public API) rather than deciding them unilaterally.
- Prefer incremental steps that keep the tree buildable and warning-clean.
- State assumptions and surface uncertainty explicitly instead of guessing.

## Coding rules

Write idiomatic C23 — no C++/Qt constructs (no classes, methods, templates,
references, exceptions, RAII, namespaces, STL/Qt containers).

- **Naming:** `snake_case` for functions, variables, and struct/union/enum
  fields; `snake_case_t` for typedef'd structs and enums; `UPPER_CASE` for
  macros, `#define` constants, and enum constants
  (e.g. `lodec_enc_bound`, `block_info_t`, `ADLNS8_MAX_CHANNELS`).
- Give each struct/enum tag a leading-underscore name and typedef it separately:
  `struct _foo { … }; typedef struct _foo foo_t;` (same for enums).
- Make non-public helpers `static` (file-local) with short, readable names; do
  not prefix them with the module or file name.
- Always brace control statements (`if`/`else`/`for`/`while`/`do`), even
  single-line bodies.
- Put the constant on the left in equality comparisons (e.g. `if (0 == rc)`) so
  an accidental single `=` is a compile error.
- Declare each variable at its first use with the narrowest practical scope;
  do not hoist declarations to the top of a function.
- **Surface errors explicitly:** check every return code / errno-style result,
  propagate failures to the caller, and never swallow an error with a silent
  fallback or bare default — especially important when parsing untrusted streams.
  List supported values as explicit cases; `default` returns an error.
- Prefer static and automatic (stack) storage over `malloc`/`free` where
  practical (one-per-process state, fixed-size buffers); when heap is genuinely
  required, pair every allocation with a clear owner and free path.
- Use fixed-width integer types from `stdint.h` (`int16_t`, `int32_t`, …) where
  exact width matters, and be deliberate about signedness — `-Wconversion` will
  warn on implicit narrowing.
- Keep implementations compact: do not split a short, linear flow into many tiny
  one-call helpers unless a helper earns its name through reuse or real clarity.
  Reuse existing helpers and shared tables instead of duplicating logic.
- **Include order**, blank line between groups, alphabetical within each group:
  (1) the corresponding header for this `.c` file, (2) C standard library
  headers, (3) system/platform headers, (4) project headers.
- Document every function, type, macro, and file-level constant with a Doxygen
  comment, including `static` ones. The `docs` target treats missing ones as errors.
- Start every source file with the two-line SPDX license header.
- Format C code with `clang-format --style=file -i src/*.[ch]`.
  `scripts/install-format-hook.sh` installs a pre-commit hook that checks it.
  `.clang-tidy` came from a C++ template and is not part of the validation.
- Commit messages: one line, preferably ≤ 60 characters.

## Codec engineering

Keep the codec free of file and CLI concerns; `main.c` stays a thin driver.

**Samples, channels, blocks**
- The codec takes interleaved signed 16-bit PCM (`work_t`) with an explicit
  channel count. It does not know the sample rate; the CLI copies it to the output.
- Differential formats predict every channel separately; joint stereo `ad8` packets
  predict the mean and the difference of the channels instead. The encoder must
  predict from *reconstructed* samples, exactly as the decoder does.
- Scaled ADLNS formats accept only whole blocks; `lodec_format_block_samples()`
  gives the size. The CLI pads the last block and restores the original length.
- Reject unsupported parameters at the API boundary with an error instead of
  misinterpreting the buffer.
- Packed data is little-endian. Do not rely on the host byte order.

**Numeric domain**
- Every format is integer except `f8` and `df8`, which exist only as references.
  Do not add floating-point math to the integer ones.
- State the Q-format of every fixed-point constant and table.
- Generate tables with `tools/make_tables.py`; do not paste numbers by hand. When a
  base or table changes, change the script too.
- Use wide intermediates for fixed-point multiplies, and saturate rather than wrap
  when converting to PCM16.
- Define how zero and the sign are coded; the logarithm of zero does not exist.

**Encoder/decoder symmetry**
- For every encoding step there is one clearly corresponding inverse. Share tables
  and constants so that the two halves cannot drift apart.
- Check `decode(encode(x))` against the expected error, and test edge inputs:
  full scale, silence, DC offset, impulses, full-scale square waves, short and
  empty input, and several channel counts.
- Decoders read untrusted data: check lengths and header fields, and never read or
  write out of bounds on malformed input.

**Speed**
- Keep the conversion loops free of allocation, file I/O, and locks. Only the
  verbose path prints.
- Dispatch the format once per call, then run a loop specialized for it.

**Determinism and data formats**
- Integer formats must give identical bytes and samples in every build. `f8` and
  `df8` have no such guarantee: Release uses `-ffast-math` and `-march=native`.
- Packed data has no header, so both sides must select the same format. Only `ad8`
  packets have one, with a version field.
- When a data layout changes, update its documentation in the same change, and
  `LODEC_BLOCK_VERSION` if the `ad8` packets change.

**Measuring**
- Compare formats by speed, table size, bits per sample, and quality (SNR and a
  perceptual metric), and always include linear PCM of similar sizes. Metrics are a
  guardrail; careful listening decides.

## Change guidance

- Add new translation units and headers to `SRCS` and `HDRS` in `CMakeLists.txt`.
  Optional formats append theirs under their `LODEC_ENABLE_*` option.
- A new format touches `lodec.h`, every `switch` in `lodec.c`, and in `main.c` the
  parser, the format name, and the help text. A new module also needs a CMake option
  and its checks in `lodec_config.h`.
- Keep `README.md`, `CHANGELOG.md`, and `docusaurus/docs/` in sync with behavior
  changes. The list of formats appears in several of them.

## Validation

There is no test suite, so validation means a warning-free build and round trips of
the affected formats.

```sh
git submodule update --init
cmake -S . -B build/Debug
cmake --build build/Debug --parallel
build/Debug/lodec --format 16 samples/gs-16b-1c-48000hz.wav /tmp/out.wav
```

- Also try a stereo sample, and a Release build (`-DCMAKE_BUILD_TYPE=Release`) when
  the conversion code changes. Integer formats must write the same file in both.
- When a change must not affect the output, compare the files from before and after
  it byte by byte.
- Debug is the default build type. Release is tuned for the host CPU, so its
  binaries are not portable.
- Code must be **warning-clean**. The GCC build enables
  `-Wall -Wextra -Wconversion -pedantic`; no extra warning flags are set for Clang
  or MSVC. Treat new warnings as defects, `-Wconversion` ones in particular.
- For parsing or buffer changes, also run with
  `-DCMAKE_C_FLAGS="-fsanitize=address,undefined"`.
- When CMake options change, check a build with that format disabled and one with
  only that format.
- API documentation: configure with `-DLODEC_BUILD_DOCS=ON` and build the `docs`
  target.
- Documentation site: `pnpm install` and `pnpm build` in `docusaurus/`.
- CI builds Debug and Release and runs `16`, `8`, `f8`, `df8`, `d8`, and `ad8`; it
  does not run the scaled ADLNS formats yet.
