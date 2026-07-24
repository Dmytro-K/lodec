# GitHub Actions workflows

Continuous integration for **lodec**.

## Workflows

- [`build_cmake.yml`](build_cmake.yml) — **CMake build**. Configures, builds, and
  runs the `lodec` executable on every push and pull request against `master`.
  Runs a matrix of `Debug` and `Release` build types on `ubuntu-latest`.

## Notes

- The `Release` build uses `-march=native`, so binaries are compiled for and run
  on the same runner — do not publish these artifacts as portable.
- There is no test suite yet; the run step (`./build/lodec`) is the current smoke
  test. Add `ctest` steps here once a test harness exists.
