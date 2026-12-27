#!/bin/sh
# XPM end-to-end tests.
#
# Fully offline: all git remotes are file:// URLs and the
# Spore index is a local directory (the sparse-fetch section
# serves a sparse tree from 127.0.0.1; its fallback check
# attempts a clone of the default index, which fails offline
# after printing the fallback warning the check asserts).
# Requires an xphage
# compiler: $XPHAGE_HOME must point at an extracted XPhage
# release archive (bin/xphage) or a compiler source tree
# (build/llvm/xphage or build/std/xphage), or set XPM_XPHAGE.
#
# Prints PASS/FAIL per step; exits non-zero if any step fails.
# The scratch directory is kept (and printed) on failure.

set -u
REPO=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
XPM="$REPO/xpm"
if [ -z "${XPHAGE_HOME:-}" ]; then
    XPHAGE_HOME="$HOME/workspace/xphage_analysis/X-Phage"
fi
export XPHAGE_HOME
if [ ! -x "$XPHAGE_HOME/bin/xphage" ] && [ ! -x "$XPHAGE_HOME/build/llvm/xphage" ] && [ ! -x "$XPHAGE_HOME/build/std/xphage" ]; then
    echo "FAIL: no xphage compiler under $XPHAGE_HOME (set XPHAGE_HOME)"
    exit 1
fi

TMP=$(mktemp -d /tmp/xpm-e2e.XXXXXX)
export XPM_CACHE_DIR="$TMP/cache"
# Isolate HOME so a developer's real ~/.config/xpm (signing key,
# require_signatures, index config) can never leak into tests.
mkdir -p "$TMP/home"
export HOME="$TMP/home"
# Runners may preset XDG_* to the real account dirs; isolate
# those too or config/keygen would escape the sandbox.
export XDG_CONFIG_HOME="$TMP/home/.config"
export XDG_CACHE_HOME="$TMP/home/.cache"
# Never count test installs: the stats section below opts back
# in explicitly, against a local mock endpoint only.
export XPM_NO_STATS=1
export NO_PROXY="127.0.0.1,localhost"
export no_proxy="127.0.0.1,localhost"
echo "xpm e2e scratch: $TMP"
FAILN=0
PASSN=0

say_pass() { PASSN=$((PASSN + 1)); echo "PASS: $1"; }
say_fail() { FAILN=$((FAILN + 1)); echo "FAIL: $1"; }

# expect_out <desc> <substring> <cmd...>
expect_out() {
    desc=$1; want=$2; shift 2
    out=$("$@" 2>&1) && rc=0 || rc=$?
    if [ $rc -eq 0 ] && printf '%s' "$out" | grep -qF "$want"; then
        say_pass "$desc"
    else
        say_fail "$desc (rc=$rc; wanted '$want'; got: $(printf '%s' "$out" | tail -3))"
    fi
}

# expect_fail_out <desc> <substring> <cmd...>
expect_fail_out() {
    desc=$1; want=$2; shift 2
    out=$("$@" 2>&1) && rc=0 || rc=$?
    if [ $rc -ne 0 ] && printf '%s' "$out" | grep -qF "$want"; then
        say_pass "$desc"
    else
        say_fail "$desc (rc=$rc; wanted failure mentioning '$want'; got: $(printf '%s' "$out" | tail -3))"
    fi
}

# expect_fail <desc> <cmd...>
expect_fail() {
    desc=$1; shift
    if "$@" >/dev/null 2>&1; then
        say_fail "$desc (command succeeded unexpectedly)"
    else
        say_pass "$desc"
    fi
}

check_file() {
    if [ -f "$2" ]; then say_pass "$1"; else say_fail "$1 (missing file $2)"; fi
}

gitc() { git -c user.email=e2e@xpm.test -c user.name="xpm e2e" "$@"; }

# ---------- 1. version ----------
expect_out "xpm version" "xpm 0.1.8" "$XPM" version

# ---------- 2. new (binary project) ----------
cd "$TMP"
expect_out "xpm new hello" "created hello" "$XPM" new hello
check_file "hello manifest" "$TMP/hello/xpm.toml"
check_file "hello entry" "$TMP/hello/src/main.xp"
check_file "hello gitignore" "$TMP/hello/.gitignore"
check_file "hello readme" "$TMP/hello/README.md"

# ---------- 3. run with argv passthrough ----------
cd "$TMP/hello"
out=$("$XPM" run -- alpha "two words" 2>&1) && rc=0 || rc=$?
if [ $rc -eq 0 ] \
    && printf '%s' "$out" | grep -qF "Hello from hello!" \
    && printf '%s' "$out" | grep -qF "arg 1: alpha" \
    && printf '%s' "$out" | grep -qF "arg 2: two words" \
    && printf '%s' "$out" | grep -qF "Compiling hello v0.1.0 (" \
    && printf '%s' "$out" | grep -qE "Finished in [0-9]+\.[0-9][0-9]s" \
    && printf '%s' "$out" | grep -qF "Running $TMP/hello/target/hello"; then
    say_pass "xpm run passes argv through (incl. spaces, Compiling/Finished/Running lines)"
else
    say_fail "xpm run argv passthrough (rc=$rc; got: $out)"
fi
check_file "build artifact in target/" "$TMP/hello/target/hello"
out=$(XPM_QUIET=1 "$XPM" build 2>&1) && rc=0 || rc=$?
if [ $rc -eq 0 ] \
    && printf '%s' "$out" | grep -qF "built $TMP/hello/target/hello" \
    && ! printf '%s' "$out" | grep -qF "Compiling" \
    && ! printf '%s' "$out" | grep -qF "Finished"; then
    say_pass "xpm build (XPM_QUIET silences Compiling/Finished)"
else
    say_fail "xpm build XPM_QUIET (rc=$rc; got: $out)"
fi

# ---------- 4. a library package ----------
cd "$TMP"
expect_out "xpm new greeter --lib" "created greeter" "$XPM" new greeter --lib
cat > "$TMP/greeter/xpm.toml" <<EOF
[package]
name = "greeter"
version = "0.1.0"
description = "Demo greeting library"
authors = ["XPM E2E"]
license = "MIT"
edition = "2025"
repository = "file://$TMP/greeter"
keywords = ["greeting", "demo"]
homepage = "https://example.com/greeter"
publisher = "greeter-team"
xphage_min = "0.1.0"

[dependencies]

[lib]
path = "src/lib.xh"

[docs]
path = "docs/"
pages = [{ title = "Getting Started", file = "getting-started.md", order = 1 }]
EOF
mkdir -p "$TMP/greeter/docs"
echo "# Getting Started" > "$TMP/greeter/docs/getting-started.md"
cd "$TMP/greeter"
gitc add -A
gitc commit -qm "greeter 0.1.0"
gitc tag v0.1.0
GREETER_HEAD=$(git rev-parse HEAD)
out=$("$XPM" check 2>&1) && rc=0 || rc=$?
if [ $rc -eq 0 ] \
    && printf '%s' "$out" | grep -qF "check OK: greeter compiles" \
    && printf '%s' "$out" | grep -qF "Compiling greeter v0.1.0 (" \
    && printf '%s' "$out" | grep -qE "Finished in [0-9]+\.[0-9][0-9]s"; then
    say_pass "xpm check (library, Compiling/Finished lines)"
else
    say_fail "xpm check (library) (rc=$rc; got: $out)"
fi

# ---------- 5. consume via direct git dependency ----------
cd "$TMP"
"$XPM" new app1 >/dev/null
cd "$TMP/app1"
expect_out "xpm add <git-url>" "added greeter 0.1.0 (git+file://" "$XPM" add "file://$TMP/greeter"
cat > src/main.xp <<'EOF'
~link "greeter"

pulse main() {
    beam greeter_hello("app1")
}
EOF
expect_out "consumer runs library pulse" "Hello, app1, from greeter!" "$XPM" run
check_file "xpm.lock written" "$TMP/app1/xpm.lock"
if grep -qF "commit = \"$GREETER_HEAD\"" "$TMP/app1/xpm.lock"; then
    say_pass "lock pins the exact commit"
else
    say_fail "lock pins the exact commit (lock: $(cat "$TMP/app1/xpm.lock"))"
fi
LOCK_SHA=$(grep '^sha256' "$TMP/app1/xpm.lock" | grep -o '[0-9a-f]\{64\}' | head -1)
if [ -n "$LOCK_SHA" ]; then
    say_pass "lock records a sha256 tree checksum"
else
    say_fail "lock records a sha256 tree checksum"
fi
expect_out "xpm list" "greeter 0.1.0 (git+file://" "$XPM" list

# ---------- 6. transitive dependency (shouter -> greeter) ----------
cd "$TMP"
"$XPM" new shouter --lib >/dev/null
cat > "$TMP/shouter/src/lib.xh" <<'EOF'
~link "greeter"
~link "string"

pulse shouter_shout(who: str) -> str {
    return str_upper(greeter_hello(who)) + "!"
}
EOF
cat > "$TMP/shouter/xpm.toml" <<EOF
[package]
name = "shouter"
version = "0.1.0"
description = "Shouts greetings (depends on greeter)"
authors = ["XPM E2E"]
publisher = "xpm-e2e"
license = "MIT"
edition = "2025"
repository = "file://$TMP/shouter"

[dependencies]
greeter = { git = "file://$TMP/greeter" }

[lib]
path = "src/lib.xh"
EOF
cd "$TMP/shouter"
gitc add -A
gitc commit -qm "shouter 0.1.0"
cd "$TMP"
"$XPM" new app3 >/dev/null
cd "$TMP/app3"
expect_out "xpm add transitive provider" "added shouter 0.1.0" "$XPM" add "file://$TMP/shouter"
cat > src/main.xp <<'EOF'
~link "shouter"

pulse main() {
    beam shouter_shout("app3")
}
EOF
expect_out "transitive dep resolves and runs" "HELLO, APP3, FROM GREETER!!" "$XPM" run
if grep -q 'name = "greeter"' "$TMP/app3/xpm.lock" && grep -q 'name = "shouter"' "$TMP/app3/xpm.lock"; then
    say_pass "lock contains the transitive closure"
else
    say_fail "lock contains the transitive closure"
fi

# ---------- 7. publish to a local index ----------
# Signatures are mandatory: publishing without a signing key is
# refused, and the old --unsigned flag is removed (hard error).
mkdir -p "$TMP/index"
git init -q "$TMP/index"
cd "$TMP/greeter"
expect_fail_out "publish refuses unsigned (no signing key)" \
    "refusing to publish unsigned" "$XPM" publish --index="$TMP/index"
expect_fail_out "publish --unsigned is removed" \
    "unsigned is no longer supported" \
    "$XPM" publish --unsigned --index="$TMP/index"
# One-time key setup for the publishes below. Pointed at via the
# environment so the default key location stays empty for the
# keygen tests in section 12.
export XPM_SIGNING_KEY="$TMP/early.key"
expect_out "keygen (early key for publish tests)" \
    "created Ed25519 signing key" "$XPM" keygen "$TMP/early.key"
expect_out "xpm publish" "published greeter 0.1.0" "$XPM" publish --index="$TMP/index"
check_file "index entry written" "$TMP/index/packages/greeter.toml"
ENTRY_SHA=$(grep '^sha256' "$TMP/index/packages/greeter.toml" | grep -o '[0-9a-f]\{64\}' | head -1)
if [ "$ENTRY_SHA" = "$LOCK_SHA" ]; then
    say_pass "index checksum matches the lock checksum"
else
    say_fail "index checksum matches the lock checksum (entry=$ENTRY_SHA lock=$LOCK_SHA)"
fi
for want in 'keywords = ["greeting", "demo"]' 'homepage = "https://example.com/greeter"' 'publisher = "greeter-team"' 'xphage_min = "0.1.0"' 'trust_level = "community"' '[docs]' 'getting-started.md'; do
    if grep -qF "$want" "$TMP/index/packages/greeter.toml"; then
        say_pass "index entry carries site metadata: $want"
    else
        say_fail "index entry carries site metadata: $want (entry: $(cat "$TMP/index/packages/greeter.toml"))"
    fi
done
if grep -qF "commit = \"$GREETER_HEAD\"" "$TMP/index/packages/greeter.toml"; then
    say_pass "index entry pins the exact commit"
else
    say_fail "index entry pins the exact commit"
fi

# ---------- 8. publish refusals ----------
echo "dirty" >> "$TMP/greeter/README.md"
expect_fail "publish refuses a dirty tree" "$XPM" publish --index="$TMP/index"
git -C "$TMP/greeter" checkout -- README.md
expect_fail "publish refuses a duplicate version" "$XPM" publish --index="$TMP/index"
sed -i 's/^publisher = .*/publisher = "Greeter Team"/' "$TMP/greeter/xpm.toml"
expect_fail_out "publish refuses a display-name publisher" "display name" "$XPM" publish --index="$TMP/index"
git -C "$TMP/greeter" checkout -- xpm.toml
sed -i 's|^repository = .*|repository = "https://github.com/someone-else/greeter"|' "$TMP/greeter/xpm.toml"
expect_fail_out "publish refuses publisher/repository owner mismatch" "does not match the repository owner" "$XPM" publish --index="$TMP/index"
git -C "$TMP/greeter" checkout -- xpm.toml

# ---------- 9. consume from the index by name ----------
cd "$TMP"
"$XPM" new app2 >/dev/null
cd "$TMP/app2"
export XPM_INDEX="$TMP/index"
out=$("$XPM" add greeter 2>&1) && rc=0 || rc=$?
if [ $rc -eq 0 ] && printf '%s' "$out" | grep -qF "added greeter 0.1.0 (registry+" \
    && printf '%s' "$out" | grep -qF "Downloading greeter v0.1.0" \
    && printf '%s' "$out" | grep -qF "Verifying checksum for greeter v0.1.0"; then
    say_pass "xpm add <name> from index (cargo-style progress lines)"
else
    say_fail "xpm add <name> from index (rc=$rc; got: $out)"
fi
cat > src/main.xp <<'EOF'
~link "greeter"

pulse main() {
    beam greeter_hello("app2")
}
EOF
expect_out "index consumer runs" "Hello, app2, from greeter!" "$XPM" run
expect_out "xpm check (consumer)" "check OK: app2 compiles" "$XPM" check

# ---------- 10. exact version + remove ----------
cd "$TMP"
"$XPM" new app4 >/dev/null
cd "$TMP/app4"
out=$(XPM_QUIET=1 "$XPM" add "greeter@=0.1.0" 2>&1) && rc=0 || rc=$?
if [ $rc -eq 0 ] && printf '%s' "$out" | grep -qF "added greeter 0.1.0" \
    && ! printf '%s' "$out" | grep -qF "Downloading"; then
    say_pass "xpm add <name>@=<version> (XPM_QUIET silences progress)"
else
    say_fail "xpm add <name>@=<version> quiet (rc=$rc; got: $out)"
fi
expect_out "xpm remove" "removed greeter" "$XPM" remove greeter
if grep -q 'greeter =' xpm.toml; then
    say_fail "remove edits the manifest"
else
    say_pass "remove edits the manifest"
fi
expect_out "list after remove" "no dependencies" "$XPM" list

# ---------- 11. yanked version round-trip (regression) ----------
# Publishing a new version rewrites the whole index entry from the
# loaded model. That rewrite must not strip a yanked version's
# yanked_reason (the Spore validator requires one, specification
# section 9) or clobber a version's distinct docs_commit.
cd "$TMP"
"$XPM" new yankee --lib >/dev/null
cat > "$TMP/yankee/xpm.toml" <<EOF
[package]
name = "yankee"
version = "0.1.0"
description = "Yank round-trip regression package"
authors = ["XPM E2E"]
publisher = "xpm-e2e"
license = "MIT"
edition = "2025"
repository = "file://$TMP/yankee"

[dependencies]

[lib]
path = "src/lib.xh"
EOF
cd "$TMP/yankee"
gitc add -A
gitc commit -qm "yankee 0.1.0"
mkdir -p "$TMP/yankindex"
git init -q "$TMP/yankindex"
expect_out "publish yankee 0.1.0" "published yankee 0.1.0" "$XPM" publish --index="$TMP/yankindex"
YENTRY="$TMP/yankindex/packages/yankee.toml"
# Hand-edit the entry the way a registry maintainer would: yank
# 0.1.0 with a reason, and pin a docs_commit distinct from the
# release commit (a valid 40-char hex hash, as validation demands).
DOCS_PIN=0123456789abcdef0123456789abcdef01234567
sed -i "s/^docs_commit = .*/docs_commit = \"$DOCS_PIN\"/" "$YENTRY"
sed -i "s/^yanked = false/yanked = true/" "$YENTRY"
sed -i 's/^trust_level = "community"/trust_level = "verified"/' "$YENTRY"
sed -i 's/^keywords = \[\]/keywords = ["yank"]/' "$YENTRY"
sed -i '/^trust_level/a homepage = "https://example.com/yankee"' "$YENTRY"
printf 'yanked_reason = "broken release: do not use"\n' >> "$YENTRY"
sed -i 's/^version = "0.1.0"/version = "0.2.0"/' xpm.toml
gitc add -A
gitc commit -qm "yankee 0.2.0"
expect_out "publish yankee 0.2.0 over yanked 0.1.0" "published yankee 0.2.0" "$XPM" publish --index="$TMP/yankindex"
if grep -qF 'yanked_reason = "broken release: do not use"' "$YENTRY"; then
    say_pass "yanked_reason survives publishing a newer version"
else
    say_fail "yanked_reason survives publishing a newer version (entry: $(cat "$YENTRY"))"
fi
if grep -qF "docs_commit = \"$DOCS_PIN\"" "$YENTRY"; then
    say_pass "distinct docs_commit survives the rewrite"
else
    say_fail "distinct docs_commit survives the rewrite (entry: $(cat "$YENTRY"))"
fi
if grep -qF 'version = "0.2.0"' "$YENTRY" && grep -qF 'yanked = true' "$YENTRY"; then
    say_pass "entry lists 0.2.0 and keeps 0.1.0 yanked"
else
    say_fail "entry lists 0.2.0 and keeps 0.1.0 yanked (entry: $(cat "$YENTRY"))"
fi
for want in 'trust_level = "verified"' 'keywords = ["yank"]' 'homepage = "https://example.com/yankee"'; do
    if grep -qF "$want" "$YENTRY"; then
        say_pass "maintainer metadata survives re-publish: $want"
    else
        say_fail "maintainer metadata survives re-publish: $want (entry: $(cat "$YENTRY"))"
    fi
done
SPORE="${SPORE:-$REPO/../spore/spore}"
if [ -f "$SPORE" ]; then
    # Via sh: a fresh checkout may not carry the +x bit.
    expect_out "spore validate accepts the rewritten entry" "0 error(s)" sh "$SPORE" validate "$TMP/yankindex"
else
    say_fail "spore validator available at $SPORE"
fi

# ---------- 12. Ed25519 signing (mandatory) ----------
# keygen -> signed publish -> verified add; tamper, incomplete
# and unsigned entries (refused unconditionally -- the old
# require_signatures opt-in is now the only behaviour, and
# opting out changes nothing); ML-DSA leg fail-loud; sparse
# index fetch; signature preservation across re-publish; key
# rotation.
unset XPM_SIGNING_KEY
cd "$TMP"
out=$("$XPM" keygen 2>&1) && rc=0 || rc=$?
KEY="$TMP/home/.config/xpm/signing.key"
if [ $rc -eq 0 ] && [ -f "$KEY" ] && [ -f "$KEY.pub" ] \
    && printf '%s' "$out" | grep -qF "public key: ed25519:"; then
    say_pass "xpm keygen creates a signing key"
else
    say_fail "xpm keygen (rc=$rc; got: $out)"
fi
MODE=$(stat -c %a "$KEY" 2>/dev/null || stat -f %Lp "$KEY" 2>/dev/null)
if [ "$MODE" = "600" ]; then
    say_pass "private key file is mode 0600"
else
    say_fail "private key file is mode 0600 (got $MODE)"
fi
PRIV=$(grep '^private_key' "$KEY" | grep -o '[0-9a-f]\{64\}')
if [ -n "$PRIV" ] && ! printf '%s' "$out" | grep -qF "$PRIV"; then
    say_pass "keygen never prints the private key"
else
    say_fail "keygen never prints the private key"
fi
expect_fail "keygen refuses to overwrite without --force" "$XPM" keygen

"$XPM" new signer --lib >/dev/null
cat > "$TMP/signer/xpm.toml" <<EOF
[package]
name = "signer"
version = "0.1.0"
description = "Signed demo library"
authors = ["XPM E2E"]
publisher = "xpm-e2e"
license = "MIT"
edition = "2025"
repository = "file://$TMP/signer"

[dependencies]

[lib]
path = "src/lib.xh"
EOF
cd "$TMP/signer"
gitc add -A
gitc commit -qm "signer 0.1.0"
mkdir -p "$TMP/signindex"
git init -q "$TMP/signindex"
expect_out "publish signs when a key exists" "signed: Ed25519 ed25519:" \
    "$XPM" publish --index="$TMP/signindex"
SENTRY="$TMP/signindex/packages/signer.toml"
if grep -qE '^public_key = "ed25519:[0-9a-f]{64}"' "$SENTRY" \
    && grep -qE '^signature = "ed25519:[0-9a-f]{128}"' "$SENTRY"; then
    say_pass "signed entry carries public_key + signature"
else
    say_fail "signed entry carries public_key + signature (entry: $(cat "$SENTRY"))"
fi
if [ -f "$SPORE" ]; then
    expect_out "spore validator verifies the signed entry" "0 error(s)" \
        sh "$SPORE" validate "$TMP/signindex"
fi
cp "$SENTRY" "$TMP/signer.toml.good"

cd "$TMP"
"$XPM" new signapp >/dev/null
cd "$TMP/signapp"
expect_out "add verifies the Ed25519 signature" \
    "Verified Ed25519 signature for signer v0.1.0" \
    env XPM_INDEX="$TMP/signindex" "$XPM" add signer

# Tamper: flip the first hex digit of the recorded checksum.
SHA1=$(grep '^sha256' "$SENTRY" | grep -o '[0-9a-f]\{64\}' | head -1)
FIRST=$(printf '%s' "$SHA1" | cut -c1)
if [ "$FIRST" = "0" ]; then REP=1; else REP=0; fi
sed -i "s/^sha256 = \"$FIRST/sha256 = \"$REP/" "$SENTRY"
cd "$TMP"
"$XPM" new tamperapp >/dev/null
cd "$TMP/tamperapp"
expect_fail_out "tampered entry is refused at add" \
    "signature verification FAILED" \
    env XPM_INDEX="$TMP/signindex" "$XPM" add signer
if [ -f "$SPORE" ]; then
    expect_fail_out "spore validator rejects the tampered entry" \
        "signature verification failed" sh "$SPORE" validate "$TMP/signindex"
fi
cp "$TMP/signer.toml.good" "$SENTRY"

# Incomplete: signature without public_key.
sed -i '/^public_key/d' "$SENTRY"
cd "$TMP"
"$XPM" new incapp >/dev/null
cd "$TMP/incapp"
expect_fail_out "incomplete signature is refused at add" \
    "incomplete signature" \
    env XPM_INDEX="$TMP/signindex" "$XPM" add signer
cp "$TMP/signer.toml.good" "$SENTRY"

# Unsigned entry: strip both fields. Refused unconditionally --
# by default, and opting out (env =0, config false) must NOT
# permit it either; the refusal says the opt-out is ignored.
sed -i '/^public_key/d;/^signature/d' "$SENTRY"
cd "$TMP"
"$XPM" new unsignedapp >/dev/null
cd "$TMP/unsignedapp"
expect_fail_out "unsigned entry is refused by default" \
    "signatures are mandatory" \
    env XPM_INDEX="$TMP/signindex" "$XPM" add signer
expect_fail_out "XPM_REQUIRE_SIGNATURES=0 does not permit unsigned" \
    "no longer permits unsigned entries" \
    env XPM_INDEX="$TMP/signindex" XPM_REQUIRE_SIGNATURES=0 "$XPM" add signer
mkdir -p "$TMP/home/.config/xpm"
printf 'require_signatures = false\n' > "$TMP/home/.config/xpm/config.toml"
expect_fail_out "require_signatures=false does not permit unsigned" \
    "no longer permits unsigned entries" \
    env XPM_INDEX="$TMP/signindex" "$XPM" add signer
rm "$TMP/home/.config/xpm/config.toml"
expect_fail_out "--require-signatures still accepted, unsigned refused" \
    "signatures are mandatory" \
    env XPM_INDEX="$TMP/signindex" "$XPM" add signer --require-signatures
cp "$TMP/signer.toml.good" "$SENTRY"

# ML-DSA leg: an entry declaring mldsa_signature must fail loud
# (no ML-DSA verifier in the stdlib yet) -- never be silently
# accepted on the Ed25519 leg alone. Appended at the end of the
# entry, it lands in the last [[versions]] block (0.1.0, the
# only version so far), so a plain add selects it.
printf 'mldsa_signature = "mldsa:00"\n' >> "$SENTRY"
cd "$TMP"
"$XPM" new mldsaapp >/dev/null
cd "$TMP/mldsaapp"
expect_fail_out "ML-DSA leg fails loud (no verifier yet)" \
    "no ML-DSA verifier" \
    env XPM_INDEX="$TMP/signindex" "$XPM" add signer
cp "$TMP/signer.toml.good" "$SENTRY"

# Re-publish: the old version's signature must survive the
# entry rewrite, and the new version is signed too.
cd "$TMP/signer"
sed -i 's/^version = "0.1.0"/version = "0.2.0"/' xpm.toml
gitc add -A
gitc commit -qm "signer 0.2.0"
expect_out "re-publish signs the new version" "signed: Ed25519 ed25519:" \
    "$XPM" publish --index="$TMP/signindex"
NSIG=$(grep -c '^signature = ' "$SENTRY")
if [ "$NSIG" = "2" ] && grep -qF 'version = "0.2.0"' "$SENTRY"; then
    say_pass "previous signature survives re-publish rewrite"
else
    say_fail "previous signature survives re-publish rewrite (signatures=$NSIG; entry: $(cat "$SENTRY"))"
fi

# Explicitly configured but missing key: hard failure.
sed -i 's/^version = "0.2.0"/version = "0.3.0"/' xpm.toml
gitc add -A
gitc commit -qm "signer 0.3.0"
expect_fail_out "missing explicit signing key fails publish" \
    "signing key not found" \
    env XPM_SIGNING_KEY="$TMP/no-such.key" "$XPM" publish --index="$TMP/signindex"

# Key rotation: a new key signs the next version, loudly.
expect_out "keygen --force rotates the key" "created Ed25519 signing key" \
    "$XPM" keygen --force
out=$("$XPM" publish --index="$TMP/signindex" 2>&1) && rc=0 || rc=$?
NSIG=$(grep -c '^signature = ' "$SENTRY")
if [ $rc -eq 0 ] && printf '%s' "$out" | grep -qF "key rotation" \
    && [ "$NSIG" = "3" ]; then
    say_pass "rotated key signs new version with a warning"
else
    say_fail "rotated key signs new version (rc=$rc signatures=$NSIG; got: $out)"
fi
if [ -f "$SPORE" ]; then
    expect_out "spore validator accepts rotated-key entry" "0 error(s)" \
        sh "$SPORE" validate "$TMP/signindex"
fi
# Sparse index fetch: serve a sparse/ tree (sharded entry +
# security files, the layout Spore generates) from a local
# HTTP server and point a github.com index URL at it via
# XPM_SPARSE_RAW_BASE. Resolution must fetch the single entry
# over HTTPS -- no index clone -- and still verify its
# signature. signer is 6 chars, so its shard is si/gn.
if command -v python3 >/dev/null 2>&1 && command -v curl >/dev/null 2>&1; then
    mkdir -p "$TMP/sparse-root/xphage-lang/Spore/main/sparse/si/gn" \
        "$TMP/sparse-root/xphage-lang/Spore/main/sparse/security"
    cp "$SENTRY" "$TMP/sparse-root/xphage-lang/Spore/main/sparse/si/gn/signer.toml"
    printf '{}\n' > "$TMP/sparse-root/xphage-lang/Spore/main/sparse/security/revocations.json"
    printf '[]\n' > "$TMP/sparse-root/xphage-lang/Spore/main/sparse/security/advisories.json"
    cat > "$TMP/serve_sparse.py" <<'PYEOF'
import functools, sys
from http.server import HTTPServer, SimpleHTTPRequestHandler
root, portfile = sys.argv[1], sys.argv[2]
handler = functools.partial(SimpleHTTPRequestHandler, directory=root)
srv = HTTPServer(("127.0.0.1", 0), handler)
open(portfile, "w").write(str(srv.server_address[1]))
srv.serve_forever()
PYEOF
    python3 "$TMP/serve_sparse.py" "$TMP/sparse-root" "$TMP/sparse.port" &
    SPARSE_PID=$!
    SPARSE_PORT=""
    i=0
    while [ $i -lt 50 ]; do
        if [ -s "$TMP/sparse.port" ]; then SPARSE_PORT=$(cat "$TMP/sparse.port"); break; fi
        i=$((i + 1)); sleep 0.1
    done
    cd "$TMP"
    "$XPM" new sparseapp >/dev/null
    cd "$TMP/sparseapp"
    out=$(env XPM_INDEX="https://github.com/xphage-lang/Spore" \
        XPM_SPARSE_RAW_BASE="http://127.0.0.1:$SPARSE_PORT" \
        XPM_CACHE_DIR="$TMP/cache-sparse" \
        "$XPM" add signer 2>&1) && rc=0 || rc=$?
    if [ $rc -eq 0 ] && printf '%s' "$out" | grep -qF "sparse index" \
        && printf '%s' "$out" | grep -qF "Verified Ed25519 signature for signer" \
        && printf '%s' "$out" | grep -qF "added signer 0.3.0"; then
        say_pass "sparse fetch resolves + verifies without cloning the index"
    else
        say_fail "sparse fetch resolves + verifies (rc=$rc port=$SPARSE_PORT; got: $out)"
    fi
    if [ -d "$TMP/cache-sparse/index" ]; then
        say_fail "sparse fetch does not clone the index"
    else
        say_pass "sparse fetch does not clone the index"
    fi
    # Sparse failure (dead raw base) falls back to cloning the
    # index, loudly. signer is not in the real Spore registry,
    # so the add then fails either way (offline clone error or
    # package-not-found) -- the fallback warning is the assert.
    cd "$TMP"
    "$XPM" new sparsefbapp >/dev/null
    cd "$TMP/sparsefbapp"
    expect_fail_out "sparse failure falls back to index clone" \
        "falling back to cloning the index" \
        env XPM_INDEX="https://github.com/xphage-lang/Spore" \
        XPM_SPARSE_RAW_BASE="http://127.0.0.1:1" \
        XPM_CACHE_DIR="$TMP/cache-sparse-fb" \
        "$XPM" add signer
    kill $SPARSE_PID 2>/dev/null
else
    say_fail "sparse: python3 + curl available for the local sparse server test"
fi

# Private keys live only in this scratch tree, deleted below.
rm -f "$KEY" "$KEY.pub" "$TMP/early.key" "$TMP/early.key.pub"

# ---------- 13. anonymous download statistics ----------
# Local mock endpoint only -- never the production counter.
# The harness exports XPM_NO_STATS=1; each scenario below opts
# back in explicitly (XPM_NO_STATS=0) with XPM_STATS_URL at
# the mock, except the opt-out scenarios themselves.
if command -v python3 >/dev/null 2>&1 && command -v curl >/dev/null 2>&1; then
    STATS_LOG="$TMP/stats.log"
    STATS_MODE="$TMP/stats.mode"
    : > "$STATS_LOG"
    echo ok > "$STATS_MODE"
    cat > "$TMP/mock_stats.py" <<'PYEOF'
import sys
from http.server import BaseHTTPRequestHandler, HTTPServer
log, portfile, modefile = sys.argv[1], sys.argv[2], sys.argv[3]
class H(BaseHTTPRequestHandler):
    def do_POST(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()
        with open(log, "a") as f:
            f.write(self.path + " " + body + "\n")
        with open(log) as f:
            n = len(f.readlines())
        mode = open(modefile).read().strip()
        self.send_response(500 if mode == "failfirst" and n == 1 else 204)
        self.end_headers()
    def log_message(self, *a):
        pass
srv = HTTPServer(("127.0.0.1", 0), H)
open(portfile, "w").write(str(srv.server_address[1]))
srv.serve_forever()
PYEOF
    python3 "$TMP/mock_stats.py" "$STATS_LOG" "$TMP/stats.port" "$STATS_MODE" &
    MOCK_PID=$!
    STATS_PORT=""
    i=0
    while [ $i -lt 50 ]; do
        if [ -s "$TMP/stats.port" ]; then STATS_PORT=$(cat "$TMP/stats.port"); break; fi
        i=$((i + 1)); sleep 0.1
    done
    STATS_URL="http://127.0.0.1:$STATS_PORT"
    ping_count() { wc -l < "$STATS_LOG" | tr -d ' '; }

    # Fresh-cache registry add pings exactly once, with exactly
    # the three documented fields.
    cd "$TMP"; "$XPM" new statapp >/dev/null; cd "$TMP/statapp"
    out=$(env XPM_NO_STATS=0 DO_NOT_TRACK=0 XPM_INDEX="$TMP/index" \
        XPM_CACHE_DIR="$TMP/cache-stats" XPM_STATS_URL="$STATS_URL" \
        "$XPM" add greeter 2>&1) && rc=0 || rc=$?
    if [ $rc -eq 0 ] && [ "$(ping_count)" = "1" ] \
        && grep -qE '^/v1/download \{"package":"greeter","version":"0\.1\.0","event_id":"[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-a[0-9a-f]{3}-[0-9a-f]{12}"\}$' "$STATS_LOG"; then
        say_pass "stats: verified registry download pings once with {package,version,event_id} only"
    else
        say_fail "stats: verified registry download pings once (rc=$rc pings=$(ping_count) log=$(cat "$STATS_LOG"))"
    fi

    # Cache hit: same cache, new project, no second ping.
    cd "$TMP"; "$XPM" new statapp2 >/dev/null; cd "$TMP/statapp2"
    out=$(env XPM_NO_STATS=0 DO_NOT_TRACK=0 XPM_INDEX="$TMP/index" \
        XPM_CACHE_DIR="$TMP/cache-stats" XPM_STATS_URL="$STATS_URL" \
        "$XPM" add greeter 2>&1) && rc=0 || rc=$?
    if [ $rc -eq 0 ] && [ "$(ping_count)" = "1" ]; then
        say_pass "stats: cache hit does not ping"
    else
        say_fail "stats: cache hit does not ping (rc=$rc pings=$(ping_count))"
    fi

    # Locked package re-fetched into an empty cache (build
    # path) is a real download and pings again.
    cd "$TMP/statapp"
    out=$(env XPM_NO_STATS=0 DO_NOT_TRACK=0 XPM_INDEX="$TMP/index" \
        XPM_CACHE_DIR="$TMP/cache-stats-lock" XPM_STATS_URL="$STATS_URL" \
        "$XPM" check 2>&1) && rc=0 || rc=$?
    if [ $rc -eq 0 ] && [ "$(ping_count)" = "2" ]; then
        say_pass "stats: locked package re-fetch pings"
    else
        say_fail "stats: locked package re-fetch pings (rc=$rc pings=$(ping_count) out=$(printf '%s' "$out" | tail -3))"
    fi

    # Git-direct dependency: not a registry install, no ping.
    cd "$TMP"; "$XPM" new statapp3 >/dev/null; cd "$TMP/statapp3"
    out=$(env XPM_NO_STATS=0 DO_NOT_TRACK=0 \
        XPM_CACHE_DIR="$TMP/cache-stats-git" XPM_STATS_URL="$STATS_URL" \
        "$XPM" add "file://$TMP/greeter" 2>&1) && rc=0 || rc=$?
    if [ $rc -eq 0 ] && [ "$(ping_count)" = "2" ]; then
        say_pass "stats: git-direct dependency does not ping"
    else
        say_fail "stats: git-direct dependency does not ping (rc=$rc pings=$(ping_count))"
    fi

    # Every opt-out: fresh cache each time, install succeeds,
    # no ping. (a) XPM_NO_STATS=1 (b) DO_NOT_TRACK=1
    # (c) stats = false in config (d) XPM_STATS_URL empty.
    optout_ok=1
    n=0
    for variant in no_stats do_not_track config empty_url; do
        n=$((n + 1))
        cd "$TMP"; "$XPM" new "statopt$n" >/dev/null; cd "$TMP/statopt$n"
        case $variant in
            no_stats)
                out=$(env XPM_NO_STATS=1 DO_NOT_TRACK=0 XPM_INDEX="$TMP/index" \
                    XPM_CACHE_DIR="$TMP/cache-stats-opt$n" XPM_STATS_URL="$STATS_URL" \
                    "$XPM" add greeter 2>&1) && rc=0 || rc=$? ;;
            do_not_track)
                out=$(env XPM_NO_STATS=0 DO_NOT_TRACK=1 XPM_INDEX="$TMP/index" \
                    XPM_CACHE_DIR="$TMP/cache-stats-opt$n" XPM_STATS_URL="$STATS_URL" \
                    "$XPM" add greeter 2>&1) && rc=0 || rc=$? ;;
            config)
                mkdir -p "$TMP/home/.config/xpm"
                printf 'stats = false\n' > "$TMP/home/.config/xpm/config.toml"
                out=$(env XPM_NO_STATS=0 DO_NOT_TRACK=0 XPM_INDEX="$TMP/index" \
                    XPM_CACHE_DIR="$TMP/cache-stats-opt$n" XPM_STATS_URL="$STATS_URL" \
                    "$XPM" add greeter 2>&1) && rc=0 || rc=$?
                rm -f "$TMP/home/.config/xpm/config.toml" ;;
            empty_url)
                out=$(env XPM_NO_STATS=0 DO_NOT_TRACK=0 XPM_INDEX="$TMP/index" \
                    XPM_CACHE_DIR="$TMP/cache-stats-opt$n" XPM_STATS_URL="" \
                    "$XPM" add greeter 2>&1) && rc=0 || rc=$? ;;
        esac
        if [ $rc -ne 0 ] || [ "$(ping_count)" != "2" ]; then
            optout_ok=0
            say_fail "stats: opt-out $variant (rc=$rc pings=$(ping_count))"
        fi
    done
    if [ $optout_ok -eq 1 ]; then
        say_pass "stats: XPM_NO_STATS / DO_NOT_TRACK / stats=false / empty XPM_STATS_URL all opt out"
    fi

    # One retry, same event_id: first response 500, then 204.
    : > "$STATS_LOG"; echo failfirst > "$STATS_MODE"
    cd "$TMP"; "$XPM" new statretry >/dev/null; cd "$TMP/statretry"
    out=$(env XPM_NO_STATS=0 DO_NOT_TRACK=0 XPM_INDEX="$TMP/index" \
        XPM_CACHE_DIR="$TMP/cache-stats-retry" XPM_STATS_URL="$STATS_URL" \
        "$XPM" add greeter 2>&1) && rc=0 || rc=$?
    echo ok > "$STATS_MODE"
    if [ $rc -eq 0 ] && [ "$(ping_count)" = "2" ] \
        && [ "$(sed -n 1p "$STATS_LOG")" = "$(sed -n 2p "$STATS_LOG")" ]; then
        say_pass "stats: one retry reuses the same event_id"
    else
        say_fail "stats: one retry reuses the same event_id (rc=$rc log=$(cat "$STATS_LOG"))"
    fi

    # Endpoint down: install still succeeds.
    cd "$TMP"; "$XPM" new statdown >/dev/null; cd "$TMP/statdown"
    out=$(env XPM_NO_STATS=0 DO_NOT_TRACK=0 XPM_INDEX="$TMP/index" \
        XPM_CACHE_DIR="$TMP/cache-stats-down" XPM_STATS_URL="http://127.0.0.1:1" \
        "$XPM" add greeter 2>&1) && rc=0 || rc=$?
    if [ $rc -eq 0 ] && printf '%s' "$out" | grep -qF "added greeter 0.1.0"; then
        say_pass "stats: unreachable endpoint never fails an install"
    else
        say_fail "stats: unreachable endpoint never fails an install (rc=$rc out=$(printf '%s' "$out" | tail -3))"
    fi

    kill $MOCK_PID 2>/dev/null
else
    say_fail "stats: python3 + curl available for the mock endpoint test"
fi

# ---------- full .xui app build (Fusion) ----------
# Template scaffold: .xui entry + fusion-ui dependency.
cd "$TMP"; "$XPM" new fusionapp --template=fusion >/dev/null
if grep -q 'entry = "src/app.xui"' "$TMP/fusionapp/xpm.toml" \
    && grep -q 'fusion-ui = { git =' "$TMP/fusionapp/xpm.toml" \
    && [ -f "$TMP/fusionapp/src/app.xui" ]; then
    say_pass "fusion template: .xui entry + fusion-ui dependency"
else
    say_fail "fusion template scaffold"
fi
# End-to-end: nested engine sources in a path dependency +
# declarative .xui entry build and run through xpm alone.
mkdir -p "$TMP/fusion-ui/src/aeoncorex/fusion/core" "$TMP/fusion-ui/src/aeoncorex/fusion/widgets"
cat > "$TMP/fusion-ui/xpm.toml" <<'TOML'
[package]
name = "fusion-ui"
version = "0.0.0"
license = "AGPL-3.0"
edition = "2025"
[lib]
path = "src/aeoncorex/fusion/fusion.xp"
TOML
mkdir -p "$TMP/fusion-ui/src/aeoncorex/fusion"
printf '// engine index\n' > "$TMP/fusion-ui/src/aeoncorex/fusion/fusion.xp"
cat > "$TMP/fusion-ui/src/aeoncorex/fusion/core/core.xp" <<'XP'
forge Fusion { text: Vec<str> root: int }
pulse fusion_new(w: int, h: int) -> Fusion { return spawn Fusion { text: spawn Vec<str> { }, root: -1 } }
pulse fusion_set_root(e: mut_ref Fusion, id: int) { e.root = id }
pulse fusion_add(e: mut_ref Fusion, parent: int, child: int) { }
pulse fusion_color(hex: str) -> int { return 0 }
pulse fusion_render(e: mut_ref Fusion, bg: int) { beam "rendered" }
pulse fusion_save_png(e: mut_ref Fusion, path: str) -> int { return 1 }
atom FUSION_STRETCH: int = 3
atom FUSION_THEME_SURFACE: int = 1
atom FUSION_FONT_TITLE: int = 20
atom FUSION_WEIGHT_SEMIBOLD: int = 600
atom FUSION_WEIGHT_BOLD: int = 700
pulse fusion_set_text(e: mut_ref Fusion, id: int, text: str) { e.text[id] = text }
XP
cat > "$TMP/fusion-ui/src/aeoncorex/fusion/widgets/widgets.xp" <<'XP'
pulse stub_node(e: mut_ref Fusion, text: str) -> int { e.text.push(text) return e.text.len() - 1 }
pulse fusion_orbit(e: mut_ref Fusion) -> int { return stub_node(e, "orbit") }
pulse fusion_vision(e: mut_ref Fusion, text: str) -> int { return stub_node(e, text) }
pulse fusion_trigger(e: mut_ref Fusion, label: str, action: int) -> int { return stub_node(e, label) }
pulse fusion_app_bar(e: mut_ref Fusion, title: str) -> int { return stub_node(e, title) }
pulse fusion_checkbox(e: mut_ref Fusion, label: str, initial: int, action: int) -> int { return stub_node(e, label) }
pulse weave_align(e: mut_ref Fusion, id: int, align: int) -> int { return id }
pulse weave_theme_role(e: mut_ref Fusion, id: int, role: int) -> int { return id }
pulse weave_elevation(e: mut_ref Fusion, id: int, level: int) -> int { return id }
pulse weave_fill_width(e: mut_ref Fusion, id: int) -> int { return id }
pulse weave_padding(e: mut_ref Fusion, id: int, px: int, py: int) -> int { return id }
pulse weave_gap(e: mut_ref Fusion, id: int, gap: int) -> int { return id }
pulse weave_corner_radius(e: mut_ref Fusion, id: int, r: int) -> int { return id }
pulse weave_typography(e: mut_ref Fusion, id: int, px: int, weight: int) -> int { return id }
XP
mkdir -p "$TMP/xuiapp/src"
cat > "$TMP/xuiapp/xpm.toml" <<TOML
[package]
name = "xuiapp"
version = "0.1.0"
license = "MIT"
edition = "2025"
[dependencies]
fusion-ui = { path = "$TMP/fusion-ui" }
[build]
entry = "src/app.xui"
TOML
cat > "$TMP/xuiapp/src/app.xui" <<'XUI'
~link "fusion-ui"
flux count: int = 0
fusion App {
    Orbit(weave().padding(16, 16).gap(12)) {
        BeamBar("Hello")
        Tick("Wi-Fi", true) { absorb "wifi" }
        Vision(f"Count: {count}").type(title, bold)
        Trigger("+") { emit "increment" }
    }
}
absorb "increment" { count = count + 1 }
XUI
cd "$TMP/xuiapp"
out=$("$XPM" run 2>&1) && rc=0 || rc=$?
if [ $rc -eq 0 ] && printf '%s' "$out" | grep -q "App: root="; then
    say_pass "xpm run builds+runs full .xui app (nested engine dep)"
else
    say_fail "xpm .xui app run (rc=$rc out=$(printf '%s' "$out" | tail -5))"
fi

# ---------- summary ----------
echo "----------------------------------------"
echo "xpm e2e: $PASSN passed, $FAILN failed"
if [ $FAILN -eq 0 ]; then
    rm -rf "$TMP"
    exit 0
fi
echo "scratch kept for debugging: $TMP"
exit 1
