![XPM — the XPhage Package Manager](assets/xpm-banner-readme.png)

# XPM — the XPhage Package Manager

[![CI](https://github.com/xphage-lang/XPM/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/xphage-lang/XPM/actions/workflows/ci.yml)
[![Latest Release](https://img.shields.io/github/v/release/xphage-lang/XPM?style=flat&label=release&color=6C63FF)](https://github.com/xphage-lang/XPM/releases/latest)
[![License](https://img.shields.io/badge/license-AGPL--3.0-00B8D4?style=flat)](LICENSE)
[![Written in XPhage](https://img.shields.io/badge/written%20in-XPhage-E040FB?style=flat)](https://github.com/xphage-lang/XPhage)
[![The XPM Book](https://img.shields.io/badge/book-The%20XPM%20Book-6C63FF?style=flat)](https://xphage-lang.github.io/xpm-book/)

XPM is the package manager for the [XPhage](https://github.com/xphage-lang/XPhage)
programming language: Cargo-style project scaffolding, builds, git-based
dependencies, a lockfile with exact commit + checksum pins, and publishing to
a **Spore** registry index. It is the first of the three ecosystem tools
(XPM → Spore → xforge) and is **written in XPhage itself**.

> Status: **v0.1.8** — full `.xui` app builds (`xpm new --template=fusion`, then `xpm run`), project templates, Cargo-style progress output, any-git-host support,
> Ed25519 signed publishing with strict publisher-username identity,
> signing-key revocation enforcement, and anonymous install counting. See *Limitations* for what is deliberately
> not here yet.

## Documentation

**[The XPM Book](https://xphage-lang.github.io/xpm-book/)** is the official
guide and reference for XPM, modelled on the Cargo Book. It covers getting
started, dependencies, the manifest and lockfile, building and running,
publishing and signing, registries and configuration, continuous
integration, and a complete per-command reference. The book always follows
the latest XPM release.

## Hosting plan

All XPhage ecosystem repositories live under the GitHub organisation
**`xphage-lang`**:

| Repo | Contents |
|---|---|
| `xphage-lang/XPhage` | the compiler and standard library |
| `xphage-lang/XPM` | this tool |
| `xphage-lang/Spore` | the registry index (one TOML file per package) |
| `xphage-lang/xforge` | the toolchain manager (future) |

Web content is hosted with **GitHub Pages, without a custom domain**:
`https://xphage-lang.github.io/<repo>` — so the registry discovery site
will be `https://xphage-lang.github.io/Spore`. (The ecosystem specification
was written against `spore.xphage.dev`; no domain exists, and the Pages
URL above is the honest current equivalent. Package resolution never
depends on the website: it reads the index as a git repository.)

## Install / build

One command installs xpm **and** the XPhage compiler it needs
(latest official releases, SHA-256 verified):

```sh
curl -sSf https://raw.githubusercontent.com/xphage-lang/XPM/main/scripts/install.sh | sh
```

Windows (PowerShell):

```powershell
irm https://raw.githubusercontent.com/xphage-lang/XPM/main/scripts/install.ps1 | iex
```

XPM is also a **component of xforge**, the unified installer
(the rustup model): `xforge install` installs compiler + XPM
together, `xforge update` refreshes both, and
`xforge component add xpm` installs XPM on its own.

Both install into `~/.xphage/bin` (one PATH entry covers `xphage`,
`xpm` and `xforge`); pass `--no-compiler` / `-NoCompiler` for the
tool only.


Download the archive for your platform from the
[latest XPM release](https://github.com/xphage-lang/XPM/releases/latest)
(Linux x86_64/ARM64, macOS arm64 (Apple Silicon only --
Intel Macs are no longer supported, as the Intel runners are
retired), Windows x86_64/ARM64; Android/Termux has no
prebuilt archive yet -- build from source),
extract it, and put `xpm` on your `PATH` (Windows: `xpm.exe`, keeping
the bundled `.dll` files next to it). You also need the
[latest XPhage release](https://github.com/xphage-lang/XPhage/releases/latest)
for your platform, `git`, and a system C++ compiler for the final link
step (g++/clang++ on Linux/macOS, MSYS2 g++ on Windows — the same
requirement as running `xphage` itself there).

```sh
export XPHAGE_HOME=/path/to/xphage-<version>-<triple>   # extracted compiler release
xpm version
```

Building XPM from source instead (POSIX): it ships as XPhage source
plus a launcher.

```sh
git clone https://github.com/xphage-lang/XPM
cd XPM
export XPHAGE_HOME=/path/to/xphage-<version>-<triple>   # or a compiler source tree
./xpm version                          # builds bin/xpm on first run
```

The launcher (`./xpm`) compiles `src/` into `bin/xpm` on first use (and
whenever the sources change), then execs it. Compiler discovery, first
match wins:

1. `--compiler=<path>` flag or `$XPM_XPHAGE`
2. `$XPHAGE_HOME/bin/xphage` (extracted release archive), then
   `$XPHAGE_HOME/build/llvm/xphage`, then `$XPHAGE_HOME/build/std/xphage`
   (compiler source tree)
3. `xphage` on `$PATH` (with `$XPHAGE_HOME` set, for `library/`)

XPM treats the compiler as an **external tool**: it is never linked in,
only invoked. `$XPHAGE_HOME` must contain `library/` and `xprt/` (both
the release-archive and source-tree layouts do), because the compiler's
own link step looks for `xprt/` relative to the working directory — XPM
stages a link to it inside each project's `target/` (a symlink on
POSIX, a junction on Windows). CI and XPM's own releases are built
with the latest official XPhage release, checksum-verified.

## Usage

```sh
xpm new <name> [--lib] [--template=tri-modular|fusion|game|web|lib]  # scaffold a project
xpm build                  # compile into target/<name>
xpm run [-- <args>...]     # build + run; args after -- reach the program
xpm check                  # compile without keeping the binary
xpm add <spec>             # add a dependency (forms below)
xpm remove <name>          # remove a dependency
xpm list                   # list locked dependencies
xpm lock                   # resolve and (re)write xpm.lock
xpm publish                # publish (always signed; signing key required)
xpm keygen [path]          # create an Ed25519 signing key (private, 0600)
xpm version | help
```

Global options: `--backend=transpiler|llvm|xil`, `--index=<location>`,
`--compiler=<path>`, `--tag=<tag>` (with `add`),
`--signing-key=<path>`, `--require-signatures` (accepted for
compatibility — signatures are always required, see *Signing*).

`xpm add` accepts:

| Form | Meaning |
|---|---|
| `xpm add fusion-ui` | latest non-yanked release from the index; the resolved version is recorded as the requirement |
| `xpm add fusion-ui@1.0` | minimum version `1.0` from the index (MVS) |
| `xpm add fusion-ui@=1.0.0` | exact version |
| `xpm add <git-url>` | direct git dependency; name from the repo basename |
| `xpm add <name>@<git-url>` | direct git dependency with an explicit name |
| `xpm add <url> --tag=v1.0.0` | git dependency pinned to a tag |

While dependencies resolve, XPM prints cargo-style progress lines
to stderr — `Fetching from Spore registry`, `Downloading <name>
v<version>`, `Verifying checksum for <name> v<version>` — so a
slow fetch never looks like a hang. `xpm build`, `xpm run` and
`xpm check` likewise print `Compiling <name> v<version> (<root>)`
before the compiler runs and `Finished in <elapsed>` after it
(`xpm run` adds `Running <binary>` before executing). Stdout
stays clean for scripts, and `XPM_QUIET=1` silences the progress
lines.

In `xpm.toml`, dependencies are written as:

```toml
[dependencies]
fusion-ui = "1.0"                                   # index, minimum version
exact-lib = "=1.0.0"                               # index, exact
git-lib   = { git = "https://example.com/lib", tag = "v1.0.0" }
local-lib = { path = "../local-lib" }               # local development only
```

A consumer uses a package by linking it and calling its pulses; XPM passes
the package's `.xh` files to the compiler for you:

```xphage
~link "fusion-ui"
```

## How builds work

`xpm build` resolves the dependency graph (from `xpm.lock` when it still
satisfies the manifest — see below), fetches any missing checkouts into the
cache (`~/.cache/xpm/pkg/<name>@<commit>/`), and invokes the compiler with,
in order: the stdlib modules the sources `~link`, each dependency's `.xh`
files (dependencies before dependents; a package contributes every `.xh`
in its `src/`, with its `[lib]` entry last), the project's own `src/*.xh`,
and finally the entry point (`[build] entry`, default `src/main.xp`). The
binary lands in `target/<name>`. Compiler output — including errors — is
passed through verbatim.

### Full `.xui` app builds (Fusion UI)

A project whose `[build] entry` is a `.xui` screen is a full
Fusion app: XPM resolves the `fusion-ui` dependency (git, path
or Spore), passes every engine source under its `src/`
(recursive `.xh`/`.xp`/`.xp0`/`.xui`, so nested module trees
like `src/aeoncorex/fusion/**` work), plus the project's own
screens/logic, plus the entry screen to the compiler, which
lowers `.xui` natively and synthesizes a screenshot main when
the project has no main of its own (a hand-written `.xp0` shell
main always wins). `xpm new myapp --template=fusion` scaffolds
exactly this; `xpm run` builds and runs it end to end.

`~link "<stdlib>"` resolves in every file of a multi-file
build in the current compiler; XPM's explicit stdlib scan
remains as a deduplicated safety net for older compilers.
Non-stdlib `~link` targets (package names) are left alone by
the compiler by design; the declarations arrive via the files
XPM passes. Tree checksums use the native crypt SHA-256, so
packages with multi-MB binary assets resolve in seconds.

## The Spore index

A Spore index is a directory (local path, `file://` path, or a git
repository cloned into the cache) containing one TOML file per package:

```
<index>/
└── packages/
    ├── fusion-ui.toml
    └── greeter.toml
```

Entry format (ecosystem specification §12; this is the format the Spore
tool will build on):

```toml
[package]
name        = "greeter"
description = "Demo greeting library"
repository  = "file:///path/to/greeter"
publisher   = "xpm-e2e"
license     = "MIT"
keywords    = ["greeting", "demo"]
homepage    = "https://example.com/greeter"
trust_level = "community"

[[versions]]
version     = "0.1.0"
tag         = "v0.1.0"
commit      = "41a32c22b6cce80b1dbd2fa30ac3680c888858a8"
docs_commit = "41a32c22b6cce80b1dbd2fa30ac3680c888858a8"
sha256      = "6d2fc7eb3817a890e4434593368a69fb57231edd8142f66c32b8ca4a8d6504d1"
xphage_min  = "0.1.0"
yanked      = false
```

A `[docs]` section from the publisher's manifest is carried into the entry
unchanged. Every version must additionally carry `public_key` and
`signature` (see *Signing* below) — signatures are mandatory, and an
unsigned entry is refused at resolution. A hybrid entry may also
declare an ML-DSA (post-quantum) leg (`mldsa_public_key` /
`mldsa_signature`); see *Signing* for how XPM handles it today.

### Index location

First match wins:

1. `--index=<location>`
2. `$XPM_INDEX`
3. `index = "..."` in `~/.config/xpm/config.toml` (root key or `[registry]`)
4. `[registries] default = "..."` in the project's `xpm.toml`
5. **Default: `https://github.com/xphage-lang/Spore`**

A location may be a local directory, a `file://` path, or any git URL.

**Sparse fetch.** When the location is an
`https://github.com/<owner>/<repo>` URL, resolution does not clone
the whole registry: it fetches just the one package's entry from
the repository's `sparse/` tree over HTTPS (the crates.io-style
sharded layout Spore generates — `sparse/3/c/cli.toml`,
`sparse/ht/tp/http.toml`, …; sparse entries are byte-identical
copies of `packages/<name>.toml`, so signature verification is
exactly as strong), together with `sparse/security/revocations.json`
and `advisories.json`, which the revocation/advisory checks
consult. If the sparse fetch fails for any reason (offline, no
`curl`, no sparse tree in that repo), XPM warns and falls back to
cloning the index repository into the cache, as before. Local
directories, `file://` paths and non-GitHub git URLs keep the
local/clone behaviour, and `xpm publish` always works on a local
index working copy (cloning first if the location is a git URL).
`$XPM_SPARSE_RAW_BASE` overrides the raw-file base
(`https://raw.githubusercontent.com`, branch `main`) for mirrors,
GitHub Enterprise, or tests.

## Project manifest — `xpm.toml`

```toml
[package]
name        = "my-app"
version     = "0.1.0"
description = "My XPhage application"
authors     = ["Your Name"]
license     = "MIT"
edition     = "2025"
repository  = "https://gitlab.com/you/my-app"   # any git host: GitHub, GitLab, Codeberg/Gitea, self-hosted; https/ssh/git/scp-style URLs all work
keywords    = ["cli"]                            # shown on the Spore site
# homepage  = "https://example.com/my-app"       # shown on the Spore site
# publisher = "your-username"                    # REQUIRED to publish: profile/organisation username only, never a display name (defaults to authors[0] only when that is itself a username)
# xphage_min = "0.1.0"                           # minimum compiler version

[dependencies]
# see the table above

[build]
entry = "src/main.xp"        # binary projects (default)

[lib]
path  = "src/lib.xh"         # library packages (default)

[registries]
default = "https://github.com/xphage-lang/Spore"   # or any git URL / local path for a private or self-hosted index
```

The name is the spec's own: **`xpm.toml`**. (An earlier XPM draft used
`XPhage.toml`; that name is still *read* as a legacy alias everywhere a
manifest is loaded, but `xpm.toml` is the only name XPM writes.)

## Lockfile — `xpm.lock`

Written by `xpm add` / `xpm lock` / any build that had to re-resolve, and
read directly by builds (no re-resolution while it satisfies the manifest —
the guarantee of spec §13.7.3). Commit it to version control.

```toml
# Auto-generated by xpm. Commit this file for reproducible builds.

[[package]]
name    = "greeter"
version = "0.1.0"
source  = "git+file:///path/to/greeter"
commit  = "41a32c22b6cce80b1dbd2fa30ac3680c888858a8"
sha256  = "6d2fc7eb3817a890e4434593368a69fb57231edd8142f66c32b8ca4a8d6504d1"
```

`source` is `registry+<index-location>`, `git+<url>`, or `path+<dir>` (the
spec's single `registry` field cannot express git-direct dependencies, so
XPM generalises it — documented deviation). Signatures live in the registry entry, not the lockfile: the lock's
commit + checksum pins are what a signature binds.

### Resolution: Minimal Version Selection

Per spec §13.7, requirements are *minimums*. The resolver walks the
requirement graph (reading each fetched package's own manifest for
transitives), selects the highest requested minimum per package, then the
**lowest** index version satisfying it — never the latest — except for a
bare `xpm add <name>`, which explicitly requests the latest release and
records it. Git dependencies are pinned by tag/rev when given, else by the
commit resolved at lock time. Yanked index versions are never selected.

### Tree checksum (the `sha256` values)

The digest is computed by XPM's own pure-XPhage SHA-256 (so checksums
work even where OpenSSL is absent; Ed25519 signing below is the part
that uses `crypt`/OpenSSL). The *algorithm* is XPM's and is stable —
"tree checksum v1", defined by the pipeline it originally used:

```sh
cd <dir>
find . -type f ! -path './.git/*' ! -path './target/*' ! -name 'xpm.lock' -print0 \
  | LC_ALL=C sort -z | xargs -0 -r sha256sum | sha256sum
```

i.e. SHA-256 of the sorted per-file `sha256sum` listing, computed
byte-identically without the external tools. Publish and
add-from-index both compute it this way; a mismatch is a hard error.

## Publishing

`xpm publish` refuses — with the reason — unless **all** of these hold:
the manifest has a name, description and license; the project is a git
repository with at least one commit and a **clean** working tree
(uncommitted `xpm.lock` changes included); the package compiles; the
version is not already in the index; and a repository URL is known
(`[package].repository` or a git remote named `origin`). It then computes
the tree checksum, and writes/merges the entry at
`<index>/packages/<name>.toml`, staging it with `git add` when the index
is a git working copy.

**Substitution:** the spec's flow opens an automated pull request against
the hosted registry. That needs hosting-platform automation that does not
exist yet, so v0.1.0 writes into a local index working copy (which may be
the cached clone of the default index) and leaves commit/push/PR to you.

## Signing (Ed25519)

Registry entries can be signed so consumers authenticate the
publisher, not just the checksum. All cryptography is OpenSSL's,
via the stdlib `crypt` module — never hand-rolled.

**Publishers** — one-time setup, then publish as usual:

```sh
xpm keygen     # writes ~/.config/xpm/signing.key (0600) + signing.key.pub
xpm publish    # the new version is signed automatically
```

The private key file is a secret: XPM never prints it, and you must
never commit or share it. Back it up; losing it means future
releases sign with a new key. Each signed version records
`public_key = "ed25519:<hex>"` and `signature = "ed25519:<hex>"`,
signing the canonical payload (version 1):

```text
spore-entry-v1
name=<name>
version=<version>
repository=<repository URL>
commit=<pinned commit>
sha256=<tree checksum>
```

`public_key` is per version, so key rotation never invalidates
older releases; XPM warns when a publish signs with a different
key than a previous version. Key location: `--signing-key=<path>`
> `$XPM_SIGNING_KEY` > `signing_key` in `~/.config/xpm/config.toml`
> the default above. **Signing is mandatory:** with no key —
default location or explicitly configured — `xpm publish` refuses
to publish, and the old `--unsigned` flag is removed (passing it
is an error). Run `xpm keygen` once; that is the whole setup.

**Consumers** — `xpm add` and resolution verify the chosen
version's signature *before downloading*: valid prints
`Verified Ed25519 signature for <name> v<version>`; unsigned,
invalid, malformed or incomplete is a hard error with **no
opt-out** — `XPM_REQUIRE_SIGNATURES=0`, `require_signatures = false`
and `--require-signatures` are still parsed (old scripts/configs
keep working), but none of them permits an unsigned entry, from
the default registry or any other; the refusal message says so
when an opt-out was set. Re-fetching a locked registry package
re-verifies its signature the same way (a locked version the
index no longer lists is refused, since it cannot be
authenticated); a cache hit still builds offline on the lock's
commit + checksum pins, which were signature-verified when the
lock was written. The Spore validator gate verifies signatures
cryptographically too, so a tampered entry cannot merge into the
registry. Full guide: `guides/signing-releases.md` in the Spore
repository.

**ML-DSA (post-quantum) leg.** A hybrid entry may carry
`mldsa_public_key` / `mldsa_signature` alongside the Ed25519
pair. The XPhage stdlib `crypt` module has no ML-DSA verifier
yet, so XPM cannot check that leg — and refuses such entries
loudly rather than silently ignoring a signature it cannot
verify (the Ed25519 leg alone is not accepted as a substitute
for an entry that declares an ML-DSA leg). `xpm publish` never
writes an ML-DSA leg, and preserves an existing version's leg
verbatim across entry rewrites. Once the stdlib gains ML-DSA
verification, XPM will verify both legs of a hybrid entry.

## Download statistics

XPM reports anonymous install counts for the Spore registry. To opt
out, set `XPM_NO_STATS=1` or `DO_NOT_TRACK=1`, add `stats = false` to
`~/.config/xpm/config.toml`, or set `XPM_STATS_URL` to an empty value.
Self-hosted registries can point `XPM_STATS_URL` at their own endpoint.

## Implementation notes

- **Language: XPhage.** The brief anticipated a possible blocker — no
  process-exec primitive — but the stdlib has one: `os_exec` (shell
  command → exit code, output inherited). Output *capture* uses the
  standard idiom for `system()`-style APIs (redirect to a temp file, read
  it back); compiler invocations deliberately use the inherited-output
  form so errors reach you verbatim. TOML parsing is XPM's own subset
  parser (`src/toml.xh`): sections, strings, arrays, inline tables, and
  `[[array]]` block splitting — enough for manifests, locks and index
  entries.
- Layout: `src/main.xp` (model, resolver, compiler bridge, commands),
  `src/toml.xh` (TOML subset), `src/util.xh` (shell/git/version helpers),
  `xpm` (launcher), `tests/run_e2e.sh` (offline end-to-end suite).
- Cache: `$XPM_CACHE_DIR` or `~/.cache/xpm/` — `pkg/<name>@<commit>/`
  immutable checkouts, `index/` for cloned indexes, `index-sparse/`
  for sparse-fetched entries + security files, `tmp/` scratch.

## Limitations

- **Signing needs OpenSSL at runtime** (via `crypt`, like TLS):
  on a machine with no OpenSSL 3/4, `keygen`/signed publish fail
  loud and signed entries cannot verify (install refuses them
  rather than skipping verification). Checksums work everywhere.
  On Windows, XPM cannot set POSIX `0600` on the key file — keep
  it in a directory only your account can read. A signature
  authenticates the key, not a person's identity; trust comes
  from key continuity, `trust_level` and maintainer review.
- **Not yet implemented commands** (spec §13 lists the full surface):
  `update`, `search`, `test`, `clean`, `verify`, `audit`, `yank`, `tree`,
  `vendor`, `doctor`, `registry add`, workspaces, feature flags.
- Publish writes to a local index working copy only — no PR automation,
  no pushing.
- ML-DSA hybrid entries are refused until the XPhage stdlib gains
  an ML-DSA verifier (see *Signing*); Ed25519-only entries are
  unaffected.
- Sparse fetch assumes the index repository's sparse tree lives
  on branch `main` (the Spore layout); a GitHub index repo without
  one simply falls back to cloning, with a warning.
- A package contributes the `.xh` files in its `src/` (non-recursive)
  plus its `[lib]` entry; multi-directory package layouts are not
  modelled yet.
- `xphage_min` in published entries comes from `[package].xphage_min`
  in the manifest, defaulting to `0.1.0` (the ecosystem release XPM
  targets) when unset.
- Re-publishing preserves maintainer-set registry metadata
  (`trust_level`, and `homepage`/`keywords`/`publisher` when the
  manifest does not set them) instead of resetting the entry.
- Version requirements are minimums with an optional `=` exact pin;
  richer range syntax (`>=`, `<`, `~`) is not parsed.
- Tested on Linux (x86_64 + ARM64, full e2e in CI) with the transpiler
  backend as default; macOS and Windows (x86_64 + ARM64) are
  smoke-tested in CI (`new` + `build` + `run`), not yet by the full
  e2e suite. `--backend` passes through to the compiler. On Windows,
  building programs needs `git` and MSYS2 `g++` on `PATH`.

## Tests

```sh
XPHAGE_HOME=/path/to/XPhage tests/run_e2e.sh
```

Fully offline (file:// git remotes, local index directory, sparse
tree served from 127.0.0.1): scaffolding, argv passthrough, library
creation, git dependencies, transitive resolution, locking (exact
commit + checksum), publishing, publish refusals (dirty tree,
duplicate version, unsigned), index resolution by name,
exact-version adds, mandatory-signature refusals (including
opt-out attempts), ML-DSA fail-loud, sparse fetch + clone fallback,
remove, and check. Prints PASS/FAIL per step and exits non-zero on
failure.

## License

XPM is an official project of AeonCoreX and part of the XPhage
ecosystem. It is free software, licensed under the GNU Affero General
Public License v3.0 (AGPL-3.0). See [LICENSE](LICENSE) for the full
text.
