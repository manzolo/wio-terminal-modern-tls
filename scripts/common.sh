# shellcheck shell=bash
# Shared settings. Every external input is pinned to a commit or checked against a hash.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK="${WORK:-$ROOT/work}"

# Firmware source: Seeed's RPC firmware with the modern TLS client from
# https://github.com/Seeed-Studio/seeed-ambd-firmware/pull/21 (author: coloz). Merged by Seeed on 2026-11-30 and released as
# v2.2.0; this recipe still builds the PR commit as it was before the merge.
FW_REPO="https://github.com/coloz/seeed-ambd-firmware"
FW_COMMIT="9a7519d5ef86c27bff05e66c17c856c6b68f0fde"
FW_VERSION="2.1.3-coloz-tls12.1"

# Realtek AmebaD Arduino core, reconciled with this exact Seeed ArduinoCore-ambd commit.
CORE_ID="realtek:AmebaD@3.0.5"
CORE_INDEX="https://files.seeedstudio.com/arduino/package_realtek.com_amebad_index.json"
CORE_COMMIT="f81bca75e433e35b2d27cadd178596888940fb5a"

# Mbed TLS: official release archive and the SHA-256 also pinned in the PR's build.mjs.
MBEDTLS_VERSION="3.6.7"
MBEDTLS_URL="https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-${MBEDTLS_VERSION}/mbedtls-${MBEDTLS_VERSION}.tar.bz2"
MBEDTLS_SHA256="a7e8bcbec0e6f761b4af24f25677626b35f762f68eef79c08677a363212d11f6"

# Seeed's official flashing tool (also carries the stock 2.1.3 images used to restore).
FLASH_TOOL_REPO="https://github.com/Seeed-Studio/ambd_flash_tool"
FLASH_TOOL_COMMIT="de56db9716f9cbf5641fe6e440b1c96033c41962"

FW_SRC="$WORK/seeed-ambd-firmware"
CLI_CONFIG="$WORK/arduino-cli.yaml"
PKG="$WORK/arduino-data/packages/realtek"
CORE_DIR="$PKG/hardware/AmebaD/3.0.5"
TOOLCHAIN_DIR="$PKG/tools/ameba_d_asdk_toolchain/1.0.1"
TOOLS_DIR="$PKG/tools/ameba_d_tools/1.0.4"
TLS_OUT="$WORK/tls"
FW_OUT="$WORK/firmware"
IMAGES="$FW_OUT/images"
FLASH_TOOL="$WORK/ambd_flash_tool"
FLASH_VENV="$WORK/flash-venv"

say() { printf '\033[1;36m==>\033[0m %s\n' "$*"; }
die() { printf '\033[1;31mERROR:\033[0m %s\n' "$*" >&2; exit 1; }
need() { command -v "$1" >/dev/null 2>&1 || die "missing command: $1 ($2)"; }

cli() { arduino-cli --config-file "$CLI_CONFIG" "$@"; }

# Clone a repository at an exact commit (shallow fetch of that commit only).
clone_at() {
  local repo="$1" commit="$2" dir="$3"
  if [ -d "$dir/.git" ] && [ "$(git -C "$dir" rev-parse HEAD)" = "$commit" ]; then return 0; fi
  rm -rf "$dir"
  git init -q "$dir"
  git -C "$dir" remote add origin "$repo"
  git -C "$dir" fetch -q --depth 1 origin "$commit"
  git -C "$dir" -c advice.detachedHead=false checkout -q FETCH_HEAD
  [ "$(git -C "$dir" rev-parse HEAD)" = "$commit" ] || die "$repo is not at $commit"
}
