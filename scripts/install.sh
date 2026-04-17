#!/bin/bash
set -e
REPO="AeonCoreX-Lab/xpm"
RELEASE_BASE="https://github.com/${REPO}/releases/latest/download"
SAFE_TMP="${TMPDIR:-/tmp}"
mkdir -p "$SAFE_TMP"

OS="$(uname -s 2>/dev/null || echo 'Windows')"
ARCH="$(uname -m 2>/dev/null || echo 'x86_64')"

if [ -d "/data/data/com.termux/files/usr/bin" ]; then
    INSTALL_DIR="/data/data/com.termux/files/usr/bin"; SUDO=""; BIN="xpm_linux_arm64"
elif [[ "$OS" == "Darwin" ]]; then
    INSTALL_DIR="/usr/local/bin"; SUDO="sudo"; BIN="xpm_mac_universal"
elif [[ "$OS" == "Linux" && "$ARCH" == "aarch64" ]]; then
    INSTALL_DIR="/usr/local/bin"; SUDO="sudo"; BIN="xpm_linux_arm64"
elif [[ "$OS" == "Linux" ]]; then
    INSTALL_DIR="/usr/local/bin"; SUDO="sudo"; BIN="xpm_linux_x64"
else
    INSTALL_DIR="${USERPROFILE}/AppData/Local/xpm/bin"; SUDO=""; BIN="xpm_windows_x64.exe"
fi

echo "🧬 Installing XPM..."
TMP="$(mktemp "${SAFE_TMP}/xpm_install.XXXXXX")"
curl -L --progress-bar "${RELEASE_BASE}/${BIN}" -o "$TMP"
chmod +x "$TMP"
mkdir -p "$INSTALL_DIR"
if [ -n "$SUDO" ]; then $SUDO mv "$TMP" "${INSTALL_DIR}/xpm"
else mv "$TMP" "${INSTALL_DIR}/xpm"; fi
echo "✔ XPM installed: ${INSTALL_DIR}/xpm"
xpm --version
