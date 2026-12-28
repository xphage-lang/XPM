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

## [0.1.8] - 2026-12-28

### Added

- Sparse index fetch: when the index location is an
  `https://github.com/<owner>/<repo>` URL (the default Spore
  registry is), resolution fetches just the one package's entry
  from the repo's sharded `sparse/` tree over HTTPS — plus the
  `sparse/security/` revocation/advisory files the verifier
  consults — instead of cloning the whole registry. Any sparse
  failure warns and falls back to cloning the index; local
  directories, `file://` paths and non-GitHub git URLs are
  unchanged, and publish still works on a local index working
  copy. `$XPM_SPARSE_RAW_BASE` overrides the raw-file base for
  mirrors/tests.
- ML-DSA (post-quantum) leg handling: `mldsa_public_key` /
  `mldsa_signature` entry fields are parsed and preserved across
  publish rewrites, and an entry carrying an ML-DSA leg is
  refused with a clear error until the XPhage stdlib gains an
  ML-DSA verifier — XPM never silently ignores a signature it
  cannot check, and the Ed25519 leg alone does not substitute
  for a declared ML-DSA leg.

### Changed

- **Signatures are now mandatory.** An unsigned registry entry
  is a hard error at resolution (previously it warned, unless
  `require_signatures` was on), re-fetching a locked version the
  index no longer lists is refused because its signature cannot
  be re-verified, and `xpm publish` refuses to publish without a
  signing key. There is no opt-out: `XPM_REQUIRE_SIGNATURES=0`,
  `require_signatures = false` and `--require-signatures` are
  still parsed for compatibility but permit nothing, and the
  refusal message says so when an opt-out was set. Publishers:
  run `xpm keygen` once, then publish as usual.

### Removed

- `xpm publish --unsigned`: the flag is gone and passing it is an
  error explaining that signatures are mandatory.

## [0.1.7] - 2026-12-14

### Added

- Full `.xui` app builds: a `.xui` `[build] entry` plus a
  `fusion-ui` dependency builds and runs end to end with
  `xpm run`. Dependency and project sources are collected
  recursively (`.xh`/`.xp`/`.xp0`/`.xui` under `src/`), so
  nested engine module trees contribute correctly; a
  dependency's own app entry is never injected.
- `xpm new --template=fusion` now scaffolds that full app
  (`.xui` entry, fusion-ui git dependency, professional
  XPhage-style screen) instead of a placeholder main.

### Fixed

- Tree checksums use the native crypt SHA-256 (identical
  digests): resolving a package with multi-MB binary assets
  no longer takes minutes of pure-XPhage hashing.
- `datetime` and `regex` recognised as stdlib `~link` names.

- Project templates: `xpm new <name> --template=tri-modular|fusion|game|web|lib`
  scaffolds a dedicated starter per shape (tri-modular .xh/.xp0
  split, Fusion .xui screen, deterministic game simulation core,
  HTTP web server, library package). Every template builds and
  runs with `xpm run` as scaffolded.

### Fixed

- macOS builds link the xprt runtime archive explicitly
  (launcher + `xpm build` pass `xprt/libxprt.a` to the
  compiler): relying on the compiler's archive lookup alone
  left undefined `xprt_*` symbols on macOS arm64.
- Builds with the current compiler again: `eprintln` (removed
  from the language in favour of `beam`/`eprint`) replaced.

## [0.1.6] - 2026-12-12

### Security

- Consumer-side signing-key revocation enforcement: an install
  signed by a key listed in the registry
  `security/revocations.json` is refused, even when the
  signature itself is valid. A package with a published
  security advisory now produces a warning at install time.

### Changed

- The README and repository description now link to The XPM Book, the
  official guide and reference that follows the latest XPM release.


## [0.1.5] - 2026-12-12

### Changed

- `xpm publish` now requires a publisher username:
  `[package].publisher` must be your profile or organisation
  username on your git host. Personal or organisation display
  names are refused before anything is written, as is a
  username that does not own the declared repository URL.


## [0.1.4] - 2026-12-12

### Added

- Anonymous install counting for Spore download counts, with
  opt-outs (`XPM_NO_STATS=1`, `DO_NOT_TRACK=1`,
  `stats = false` in `~/.config/xpm/config.toml`, or an
  empty `XPM_STATS_URL`); `XPM_STATS_URL` can also point at
  a self-hosted endpoint.

## [0.1.3] - 2026-12-12

### Fixed

- Recognise the `task`, `csv` and `gfx` standard-library modules
  when resolving `~link` dependencies, so packages using the
  current `net` module (which links `task`) compile and publish
  with XPhage 0.1.1.


## [0.1.2] - 2026-12-12

### Added

- `xpm keygen` now ends with the next steps (publish a new
  version, share only the public key); the signed-publish
  flow is documented end to end in the README's *Signing*
  section.

### Fixed

- User config, cache and `~` expansion now honour
  `$XDG_CONFIG_HOME` / `$XDG_CACHE_HOME` and `$HOME` before
  the OS account database, so `xpm keygen`, the signing key
  lookup and `require_signatures` agree in CI sandboxes,
  containers and Termux (where the passwd home is not the
  real config home).

### Removed

- macOS x86_64 (Intel) release archives: the Intel Mac
  runners are retired and the extra build time/compute is
  not sustainable; macOS arm64 (Apple Silicon) continues.
  The installer now says so plainly instead of 404ing, and
  likewise explains that Android/Termux has no prebuilt
  archive yet (source build).

### Security

- Ed25519 registry signing: `xpm keygen` creates a local signing
  key (private half in a `0600` file, never printed or
  committed); `xpm publish` signs the canonical entry payload
  (name, version, repository, commit, sha256) and records
  per-version `public_key` + `signature`; resolution verifies
  the signature before downloading and hard-fails on an invalid,
  malformed or incomplete one. Unsigned legacy entries warn
  clearly, and `require_signatures` (config, environment or
  `--require-signatures`) refuses them. Re-publishing preserves
  existing versions' signatures and maintainer metadata
  (`pub_key`, `stats_url`).

## [0.1.1] - 2026-12-11

XPM v0.1.1 — a small, focused release since
[v0.1.0](https://github.com/xphage-lang/XPM/releases/tag/v0.1.0):
Cargo-style progress output so fetching and building no longer
happen in silence, and a fix so git dependencies work from any
git host, not only GitHub-shaped remotes. No command, manifest
or lockfile format changes.

### Added

- Cargo-style progress lines on stderr while resolving
  dependencies: `Fetching from Spore registry` when the index
  is cloned or updated, `Downloading <name> v<version>` per
  package fetched, and `Verifying checksum for <name>
  v<version>` before the SHA-256 tree checksum is compared
  against the index or `xpm.lock`. Stdout is unchanged;
  `XPM_QUIET=1` silences the progress lines.

- Cargo-style build progress on stderr: `xpm build`, `xpm run`
  and `xpm check` print `Compiling <name> v<version> (<root>)`
  before the compiler runs and `Finished in <elapsed>` (e.g.
  `Finished in 0.42s`) once it succeeds; `xpm run` also prints
  `Running <binary>` before executing the program. A failed
  compile prints no `Finished` line. `XPM_QUIET=1` silences
  these lines too.

### Fixed

- Any-git-platform URLs: scp-style `user@host:path` remotes
  (GitLab, Codeberg/Gitea, self-hosted) are now recognised for
  direct git dependencies and index locations, not only
  `git@` GitHub-style remotes, and a bare scp-style URL is no
  longer misread as a `<name>@<url>` dependency spec.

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
- Developed and tested on Linux (x86_64 + ARM64 e2e in CI);
  macOS and Windows (x86_64 + ARM64) are smoke-tested in CI
  (`new` + `build` + `run` a hello project), not yet by the
  full e2e suite. A package tree containing symlinks hashes
  by following them (the stdlib cannot detect symlinks), and
  a Windows checkout with `core.autocrlf` enabled can hash
  differently from the same commit on POSIX — XPM's own
  fetches clone with `core.autocrlf=false` to avoid that.

## [0.1.0] - 2026-12-11

The first release of XPM, the package manager for the
[XPhage](https://github.com/xphage-lang/XPhage) programming
language, matching the first stable compiler release. XPM is
**written in XPhage itself** and treats the compiler as an
external tool, discovered via `--compiler`, `$XPM_XPHAGE`,
`$XPHAGE_HOME`, or `PATH`.

### Added

- XPM is a **component of xforge**, the unified installer (the
  rustup model): `xforge install` installs the compiler and
  XPM together (latest release archive, SHA-256 verified),
  `xforge update` refreshes both, and
  `xforge component add xpm` installs XPM individually.

- **Windows and Linux ARM64 support.** Release archives now
  cover the same six platforms as the XPhage compiler: Linux
  x86_64 + ARM64, macOS arm64 + x86_64, and Windows x86_64 +
  ARM64 (`.zip` with `xpm.exe` plus its bundled MinGW runtime
  DLLs). The shell layer is cmd.exe-aware (quoting, `rmdir` /
  `move` / `mklink /J` junction staging, `.exe` handling,
  drive-letter paths), and the tree checksum is computed in
  pure XPhage (own SHA-256 implementation) instead of the
  POSIX `find | sort | sha256sum` pipeline, producing
  byte-identical checksums on every platform. On Windows,
  building programs needs `git` and MSYS2 `g++` on `PATH`
  (the same requirement as running xphage itself there).
- Compiler discovery accepts the extracted **release-archive
  layout** (`$XPHAGE_HOME/bin/xphage[.exe]`) in addition to a
  compiler source tree, in both `xpm` itself and the POSIX
  launcher. CI and the release workflow build XPM with the
  **latest official XPhage release** for each platform
  (checksum-verified against its `SHA256SUMS`, fail-loud)
  instead of a from-source seed compiler.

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

### Fixed

- CI/release compiler fetch no longer depends on the `gh`
  CLI being on `PATH` (the MSYS2 shell on Windows runners
  starts with a minimal `PATH` without GitHub CLI, which
  failed every Windows job instantly): `fetch-xphage.sh`
  tries `gh`, then falls back loudly to `curl` + the public
  GitHub API, with the same mandatory `SHA256SUMS`
  verification either way. Windows DLL bundling now also
  covers `/usr/bin` DLLs and fails in the build step, with
  `ldd` output, if anything is unresolved. Linux CI puts
  the fetched compiler on `PATH` so the Spore validator
  launcher can find it in the release-archive layout.
