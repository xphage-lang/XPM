# Changelog

All notable changes to XPM are documented here.

Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/);
versioning follows [Semantic Versioning](https://semver.org/) — see
[RELEASING.md](RELEASING.md) for how a release is cut.

**How this file is used:** entries go under `[Unreleased]` *as the work
happens* — in the same commit or PR as the change, not reconstructed
afterward from memory or commit messages. When `scripts/cut-release.sh`
runs at release time, it moves `[Unreleased]`'s content under the new
version heading automatically and generates the GitHub release body
from it — see [RELEASING.md](RELEASING.md). An empty `[Unreleased]`
at release time means nothing gets published, so keep it current.

Group entries under `Added`, `Changed`, `Fixed`, `Removed`, or
`Security` (omit sections that don't apply). Write each entry as one
clear sentence describing the user- or contributor-facing effect.
A `Known gaps` section may follow the groups when a release ships
with limitations worth stating plainly — honesty about gaps is part
of the release notes, not an afterthought.

## [Unreleased]

The first release of XPM, the package manager for the
[XPhage](https://github.com/xphage-lang/XPhage) programming
language, matching the first stable compiler release. XPM is
**written in XPhage itself** and treats the compiler as an
external tool, discovered via `--compiler`, `$XPM_XPHAGE`,
`$XPHAGE_HOME`, or `PATH`.

### Added

- Publish now carries Spore site metadata from `xpm.toml` into the
  registry entry: `keywords`, `homepage`, `publisher` (falling back to
  `authors[0]`), and `xphage_min`; re-publishing preserves
  maintainer-set `trust_level`/`homepage`/`keywords`/`publisher`
  instead of resetting them.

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

### Known gaps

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
- Developed and tested on Linux; macOS is smoke-tested in CI,
  Windows is not yet supported or verified.
