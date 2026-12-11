# Changelog

## v0.1.0 — 2026-12-10

The first release of XPM, the package manager for the
[XPhage](https://github.com/xphage-lang/XPhage) programming
language, matching the first stable compiler release. XPM is
**written in XPhage itself** and treats the compiler as an
external tool, discovered via `--compiler`, `$XPM_XPHAGE`,
`$XPHAGE_HOME`, or `PATH`.

### What it does

- Cargo-style project workflow: `xpm new [--lib]`, `build`,
  `run [-- <args>...]`, `check`.
- Dependencies from git URLs or from a **Spore** registry index
  (`xpm add`, `remove`, `list`), resolved with minimum-version
  selection.
- `xpm lock` writes a lockfile pinning exact commits plus
  SHA-256 tree checksums; transitive dependencies resolve.
- `xpm publish` publishes to a Spore index, refusing dirty
  working trees and duplicate versions, and preserving
  yanked-version metadata in existing entries.
- Global options: `--backend=transpiler|llvm|xil`,
  `--index=<location>`, `--compiler=<path>`, `--tag=<tag>`.

### Known limitations

- **No package signatures yet.** The ecosystem specification's
  Ed25519 signing is not implemented (the stdlib `crypt` module
  is still a stub); integrity rests on mandatory SHA-256
  checksums and exact commit pins, which are verified.
- Commands from the full specification surface not yet
  implemented: `update`, `search`, `test`, `clean`, `verify`,
  `audit`, `yank`, `tree`, `vendor`, `doctor`, `registry add`,
  workspaces, feature flags.
- Publishing writes to a local index working copy only — no PR
  automation, no pushing.
- Version requirements are minimums with an optional `=` exact
  pin; richer range syntax is not parsed yet.
- Developed and tested on Linux; other platforms are not yet
  verified.
