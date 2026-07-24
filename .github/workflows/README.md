# GitHub Actions workflows

Continuous integration for **lodec**.

## Workflows

- [`build_cmake.yml`](build_cmake.yml) — **CMake build**. Configures, builds, and
  runs the `lodec` executable on every push and pull request against `master`.
  Builds `Debug` and `Release` in separate directories within one
  `ghcr.io/dmytro-k/lodec-ci:ubuntu-26.04` container. Each executable contains
  both default-enabled formats and runs the reference WAV round trip with
  `--format 8` and `--format 16`.
- [`build_ci_image.yml`](build_ci_image.yml) — **CI container image**. Builds
  `.github/docker/lodec-ci.Dockerfile` and publishes it to GHCR after relevant
  changes on `master`, on manual dispatch, and on a weekly schedule. Pull
  requests build the image without publishing it.

## Notes

- The CI image contains CMake, Doxygen, Graphviz, GCC, libsndfile, and
  pkg-config. It is rebuilt weekly to pick up security and package updates.
- Before the first CMake workflow can use the image, run **Build CI image**
  manually or wait for its first successful `master` run. If both workflows
  start on the bootstrap commit, rerun **CMake build** after the image has been
  published.
- The `Release` build uses `-march=native`, so binaries are compiled for and run
  on the same runner — do not publish these artifacts as portable.
- There is no test suite yet; the WAV round-trip run step is the current smoke
  test. Add `ctest` steps here once a test harness exists.
