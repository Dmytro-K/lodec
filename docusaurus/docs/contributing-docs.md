---
title: Documentation workflow
description: Run and maintain the Docusaurus documentation site with pnpm.
---

# Documentation workflow

lodec has two documentation outputs:

- the Docusaurus site in `docusaurus/`, containing guides and manually curated
  reference pages;
- generated Doxygen API documentation for the C sources.

Run Docusaurus commands from its directory so the codec repository root stays
independent of the JavaScript toolchain.

## Install

Node.js 20 or newer is required.

```bash
cd docusaurus
pnpm install
```

Commit `pnpm-lock.yaml` whenever dependencies change.

## Develop

```bash
pnpm start
```

Docusaurus starts a local development server at `http://localhost:51275` and
reloads when source files change.

Documentation pages are Markdown files under `docs/`. The landing page and
styling live under `src/`.

## Verify

```bash
pnpm build
```

The production build checks routes and links, then writes static output to
`build/`. Preview that exact output with:

```bash
pnpm serve
```

Generated directories are ignored by Git.

## Generate the C API reference

Enable Doxygen when configuring the C project:

```bash
cmake -S . -B build/docs -DLODEC_BUILD_DOCS=ON
cmake --build build/docs --target docs --parallel
```

The `docs` target belongs to the default `all` build when
`LODEC_BUILD_DOCS=ON`, so a regular `cmake --build build/docs` also generates
it. The HTML entry point is `build/docs/docs/html/index.html`.

## Keep content grounded

lodec is still an early prototype. When behavior changes:

1. update the corresponding documentation page in the same change;
2. describe implemented behavior separately from planned design;
3. avoid treating the current packed buffer as a stable bitstream;
4. verify the C build, Doxygen target, and `pnpm build`.
