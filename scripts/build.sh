#!/bin/bash
# ============================================================
# XPM Build Script v1.0.0
# Builds the xpm binary for the current platform.
# ============================================================
set -e

GREEN='\033[1;32m'
CYAN='\033[1;36m'
YELLOW='\033[1;33m'
RED='\033[1;31m'
NC='\033[0m'

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${REPO_ROOT}/build"

BUILD_TYPE="${BUILD_TYPE:-Release}"
ENABLE_TESTS="${ENABLE_TESTS:-ON}"
JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.logicalcpu 2>/dev/null || echo 4)}"

echo -e "${CYAN}🧬 XPM Build v1.0.0${NC}"
echo -e "   Root: ${REPO_ROOT}"
echo -e "   Type: ${BUILD_TYPE}  Jobs: ${JOBS}"
echo ""

cmake -S "$REPO_ROOT" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DXPM_BUILD_TESTS="$ENABLE_TESTS" \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

cmake --build "$BUILD_DIR" --parallel "$JOBS"

# SHA256 for release artifacts
for bin in "$BUILD_DIR/xpm" "$BUILD_DIR/xpm.exe"; do
    [ -f "$bin" ] || continue
    if command -v sha256sum &>/dev/null; then
        sha256sum "$bin" | awk '{print $1}' > "${bin}.sha256"
    elif command -v shasum &>/dev/null; then
        shasum -a 256 "$bin" | awk '{print $1}' > "${bin}.sha256"
    fi
done

echo ""
echo -e "${GREEN}✔ Build complete → ${BUILD_DIR}/xpm${NC}"

if [ "${RUN_TESTS:-0}" = "1" ] && [ "$ENABLE_TESTS" = "ON" ]; then
    echo ""
    echo -e "${CYAN}Running tests...${NC}"
    ctest --test-dir "$BUILD_DIR" --output-on-failure --parallel "$JOBS"
fi
