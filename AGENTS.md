# AGENTS.md

Guidance for AI agents working on **lodec**. Read it before making changes.

## Project

lodec is a **low-complexity, logarithm-based audio codec** written in C. It is at
the earliest stage: the repository is essentially a stub, so almost all of the
real codec still needs to be built. Be honest about that — do not describe planned
code as if it already exists.

- **Name:** lodec, short for "low-complexity logarithm-based audio codec".
- **Language:** C, targeting **C23** (`CMAKE_C_STANDARD 23`, extensions on).
  This is a C project — not C++, not Qt.
- **Current state:** `src/main.c` is a Hello World placeholder; there is no
  encoder, decoder, bitstream, or DSP code yet. `README.md` is a single title line.
- **Build system:** plain CMake, one executable `lodec` built from `set(SRCS …)`.
- **No test suite, ctest wiring, or `docs/` directory exists yet.** Do not
  reference these as if they do. Adding them is reasonable *future* guidance as
  the codec grows.

## Communication

Because the project is a near-empty stub, match the scope of your change to the
size of the request and stay grounded in what actually exists.

- Make surgical, minimal changes: touch only what the task requires; keep
  implementations compact.
- Do not fabricate modules, tests, dependencies, a defined audio format, or
  infrastructure. If something does not exist, say so.
- Ask before large architectural commitments (codec/bitstream format, module
  layout, dependencies, public API) rather than deciding them unilaterally.
- Prefer incremental steps that keep the tree buildable and warning-clean.
- State assumptions and surface uncertainty explicitly instead of guessing.

## Coding rules

Write idiomatic C23 — no C++/Qt constructs (no classes, methods, templates,
references, exceptions, RAII, namespaces, STL/Qt containers). These conventions
apply from the first real codec code onward.

- **Naming:** `snake_case` for functions, variables, and struct/union/enum
  fields; `snake_case_t` for typedef'd structs and enums; `UPPER_CASE` for
  macros, `#define` constants, and enum constants
  (e.g. `decode_frame`, `sample_rate`, `codec_state_t`, `LODEC_MAX_CHANNELS`).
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
- Formatting and linting configs (`.clang-format`, `.clang-tidy`) are present at
  the repo root. If you rely on them, run `clang-format` / `clang-tidy` — but be
  aware they were inherited from a template and may not yet reflect this
  project's intent; align the config with these rules if they conflict rather
  than silently following stale settings.
- Keep `README.md` (and any future format docs) in sync with behavior changes.
- Commit messages: one line, preferably ≤ 60 characters.

## Codec engineering

Domain guidance for when real DSP/codec code exists. Items about code that does
not exist yet are marked accordingly. Keep the codec's core logic free of I/O and
CLI concerns so it can be exercised directly; `main.c` should stay a thin driver.

**Sample formats, rates, channels, framing**
- State supported input/output sample formats precisely (e.g. PCM signed
  int16 little-endian, or float32 in [-1.0, 1.0]) and use fixed-width sample types.
- Document supported sample rates and channel layout / interleaving (mono,
  interleaved stereo L/R, or planar), and how frames are laid out in memory and
  in the bitstream.
- Pin down frame/block size (samples per channel per frame) as a named constant;
  handle the trailing partial frame deliberately.
- Validate format/rate/channel parameters at the API boundary and return a clear
  error on unsupported combinations instead of misinterpreting the buffer.
- Keep endianness explicit for anything crossing a file or the wire; do not rely
  on host byte order.

**Numeric domain (central to a log-based codec)**
- Choose one numeric domain deliberately and document it at the top of the DSP
  code: fixed-point (state the Q-format and word width, e.g. Q15/Q31) or
  floating-point (state float vs double). Do not mix casually.
- Fixed-point favors determinism, low complexity, and portability but needs
  explicit scaling/overflow discipline; floating-point is easier to reason about
  but risks reproducibility. Record the tradeoff chosen and why.
- For the log/exp core, decide the representation up front (log base, fixed-point
  tables vs `logf`/`expf`, table sizes, interpolation) — it drives both accuracy
  and cycle cost, the defining constraint of a low-complexity codec.
- Make every scaling factor a named constant with a comment on its Q-format;
  generate lookup tables from a documented formula (checked-in generator or
  comment), not hand-pasted magic numbers.

**Encoder/decoder symmetry and round-trip**
- Design encoder and decoder as mirror images; for every forward transform,
  quantization, or log-domain step there is one clearly-corresponding inverse.
- Share quantization/log/exp tables and frame constants via a single header so
  the two halves cannot drift apart.
- *Once encode/decode exist:* make a round-trip test (`decode(encode(x))`) the
  primary regression, comparing against reference within the design's tolerance
  (bit-exact if lossless-by-design, otherwise bounded error).
- Test edge inputs: full-scale (±max), digital silence, DC offset, single-sample
  impulses, loudest/quietest signals, plus short final frames and empty input.

**Numeric robustness and real-time safety**
- Guard integer overflow in accumulators and fixed-point multiplies (wide
  intermediates, e.g. int32/int64 for int16 samples); saturate rather than wrap
  on output conversion, with an explicit rounding mode.
- Guard the log domain: `log` of zero/negative is undefined — define how silence
  and sign are handled (epsilon floor, or separate sign/magnitude encoding).
- In float paths, defend against NaN/Inf propagation and denormals; document any
  reliance on flush-to-zero.
- Keep the per-sample/per-frame path allocation-free: allocate working buffers
  once at init (sized from frame size and channel count) and reuse them; no
  `malloc`/`free`, file I/O, locks, or `printf` in the hot path.
- Separate a `codec_init` / `codec_free` lifecycle from steady-state
  `encode_frame` / `decode_frame` so allocation and validation stay out of the
  tight loop; enforce bounds (max frame size, max channels) explicitly.
- Add asserts / bounded checks on invariants (sample ranges, buffer sizes, table
  indices) in Debug builds.

**Determinism and bitstream (once a format exists)**
- Decide and document whether output is bit-exact reproducible. This is a
  realistic, valuable goal for a low-complexity codec and greatly simplifies
  testing — but note it is **at odds with the current Release build**, which
  forces `-ffast-math` (reassociation, no strict NaN/Inf) and `-march=native`
  (host-specific instructions). If bit-exact reproducibility becomes a
  requirement, those flags must be revisited (e.g. drop `-ffast-math`, use
  `-ffp-contract=off`, fix the target arch) and exact-math paths kept in
  integer/fixed-point.
- Avoid other platform-dependent constructs: reliance on `long double` width,
  FMA-contraction-sensitive results, or unspecified evaluation order affecting
  accumulation. Rely on no uninitialized memory, addresses, or timestamps.
- When a bitstream is introduced, treat it as a contract: write down exact
  header/per-frame layout, bit/byte order, and field widths, and signal sample
  rate / channels / frame size in the header. Include a **format version field**
  from day one; have the decoder validate it and reject unknown streams cleanly.
- Treat the format as unstable until reference vectors exist. When the format
  changes, update the doc, bump the version, and regenerate vectors in the same
  change so code, docs, and tests never drift.
- Track **complexity as a first-class metric** (rough cycles-per-sample or
  encode/decode time on a fixed clip, plus peak/steady-state memory) alongside
  objective quality (SNR/PSNR). Remember objective metrics are a guardrail;
  final lossy-codec quality is judged by careful listening.

## Change guidance

- Keep changes surgical, C-idiomatic, and honest about the stub stage.
- When adding new translation units, add them to the `set(SRCS …)` list in
  `CMakeLists.txt` (which feeds `add_executable(${PROJECT_NAME} ${SRCS})`) so
  they compile and link.
- Cover new logic with tests *once a test harness exists* (round-trip and
  reference-vector tests are the natural first ones). There is no test harness
  today — this is future guidance, not existing infrastructure.

## Validation

Only the commands below work today. There is no test suite or ctest wiring, so
validation currently means a clean, warning-free build and a successful run.

- **Configure:** `cmake -S . -B ~/_build/lodec-copilot`
- **Build:** `cmake --build ~/_build/lodec-copilot` (add `--parallel` to use all cores)
- **Run:** `~/_build/lodec-copilot/lodec`
- **Full check:** `cmake -S . -B ~/_build/lodec-copilot && cmake --build ~/_build/lodec-copilot --parallel && ~/_build/lodec-copilot/lodec`
- Default build type is **Debug** (adds `-ggdb3`). **Release**
  (`-DCMAKE_BUILD_TYPE=Release`) is aggressive and host-specific:
  `-O3 -march=native -mtune=native -ftree-vectorize -funroll-loops -flto`
  and, importantly, `-ffast-math` — so Release output is neither portable nor
  bit-reproducible (see Codec engineering › Determinism).
  `compile_commands.json` is exported at `build/compile_commands.json` for
  editor/LSP tooling.
- Code must be **warning-clean**. The GCC build enables
  `-Wall -Wextra -Wconversion`; no extra warning flags are set for Clang or MSVC
  yet. Treat new warnings as defects, not noise, and watch `-Wconversion` in
  particular — silent sample-type narrowing matters a lot in a codec. Consider
  tightening the flag set (`-pedantic`, `-Wformat=2`, `-Werror`) as the codebase
  matures.
- Do **not** run `ctest` or reference a test directory — none exist. `~/_build/lodec-copilot/lodec`
  is the current smoke test. As the codec takes shape, add a harness (e.g. CTest
  via `enable_testing()` / `add_test`) with round-trip and reference-vector
  checks — future work, not existing infrastructure.
