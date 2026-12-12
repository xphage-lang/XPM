# Releasing XPM

XPM uses the same changelog-first release flow as the main
[XPhage](https://github.com/xphage-lang/XPhage) repo. The
release body is never hand-written at release time and never
GitHub's auto-generated notes: it is `CHANGELOG.md`'s
`[Unreleased]` section, extracted by `scripts/cut-release.sh`.

## Before tagging

1. Make sure `CHANGELOG.md`'s `[Unreleased]` section describes
   everything in this release (entries are added there *as the
   work happens*, in the same commit as the change). An empty
   `[Unreleased]` fails the release preflight — nothing is
   published.
2. Make sure the version agrees in all three places:
   - `VERSION` (the single source the preflight checks first)
   - the `xpm <version>` strings in `src/main.xp`
   - the tag you are about to push (`v<version>`)
3. CI must be green on `main`.

Preview the exact release notes locally at any time:

```sh
bash scripts/cut-release.sh notes v0.1.0
```

## Cutting a release

```sh
git tag v0.1.0
git push origin v0.1.0
```

That is all. `.github/workflows/release.yml` then:

1. **Preflight** — checks the tag against `VERSION` and
   `src/main.xp`, extracts the `[Unreleased]` notes, and fails
   in seconds if either check fails, before any build starts.
2. **Build** — builds the `xpm` binary natively per platform
   with the **latest official XPhage release** for that
   platform, downloaded from `xphage-lang/XPhage` and verified
   against its `SHA256SUMS` by `scripts/fetch-xphage.sh`
   (fail-loud: a failed lookup or checksum fails the release;
   there is no fallback to building the compiler from source,
   which would ship an XPM built by a compiler users do not
   have). Each binary is smoke-tested (`xpm version`,
   `xpm help`; on Windows also `xpm new` + `xpm run` a hello
   project and running without MSYS2 on `PATH`), then packaged
   as `xpm-<version>-<triple>.tar.gz` — Windows:
   `xpm-<version>-<triple>.zip` with `xpm.exe` plus its bundled
   MinGW runtime DLLs — containing binary + README + CHANGELOG
   + LICENSE + BUILD-INFO (which records the XPhage release
   version used):
   - `x86_64-unknown-linux-gnu` (ubuntu-24.04)
   - `aarch64-unknown-linux-gnu` (ubuntu-24.04-arm)
   - `aarch64-apple-darwin` (macos-15)
   (macOS x86_64/Intel is intentionally not built: the
   Intel Mac runners are retired and the extra build
   time/compute is not sustainable -- Apple Silicon only.)
   - `x86_64-pc-windows-gnu` (windows-2022)
   - `aarch64-pc-windows-gnullvm` (windows-11-arm)

   Windows needs MSYS2 on the runner only for the `g++` the
   compiler's link step invokes and for `unzip`; the compiler
   itself is the official release binary. CI uses the same
   latest-release fetch on every platform.
3. **GitHub Release** — collects the archives, writes
   `SHA256SUMS`, and publishes the release titled
   `XPM v<version>` with install instructions, the asset
   table, and the changelog notes.
4. **Update CHANGELOG.md** — runs `scripts/cut-release.sh bump`,
   moving `[Unreleased]` under a dated `## [<version>]`
   heading and leaving `[Unreleased]` empty, then commits that
   back to the default branch as `github-actions[bot]`. If the
   branch has moved past the tag, this push is rejected and
   fails loudly — bump `CHANGELOG.md` by hand then.

Any platform build failing means no release is published
(partial releases are impossible by design).

## Retrying a release

If a run fails after the tag exists (e.g. a runner queue
cancellation), either re-run the failed jobs on the run page,
or dispatch the Release workflow manually with the existing
tag as input. The release job then refreshes assets and notes
in place instead of failing on "release already exists".
