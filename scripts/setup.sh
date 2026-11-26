#!/usr/bin/env bash
# Download and verify everything the build needs, into ./work (nothing is installed system-wide).
# Steps: firmware source at a pinned commit, an isolated arduino-cli with the Realtek AmebaD core, the core
# reconciled with a pinned Seeed commit (every file checked against its Git hash), Mbed TLS checked against its
# SHA-256, then the private Mbed TLS library built with the PR's own builder.
source "$(dirname "$0")/common.sh"

need git "https://git-scm.com"
need curl "your distribution's package"
need node "Node.js 20 or newer"
need arduino-cli "https://arduino.github.io/arduino-cli/latest/installation/"
need python3 "your distribution's package"
node -e 'process.exit(parseInt(process.versions.node) >= 20 ? 0 : 1)' || die "Node.js 20 or newer is required"

mkdir -p "$WORK" "$TLS_OUT"

say "Firmware source $FW_REPO @ ${FW_COMMIT:0:7}"
clone_at "$FW_REPO" "$FW_COMMIT" "$FW_SRC"

say "Isolated arduino-cli configuration in $WORK"
cat > "$CLI_CONFIG" <<EOF
board_manager:
  additional_urls:
    - $CORE_INDEX
directories:
  data: $WORK/arduino-data
  downloads: $WORK/arduino-downloads
  user: $WORK/arduino-user
EOF
cli core update-index
if [ ! -f "$CORE_DIR/platform.txt" ]; then
  say "Installing $CORE_ID (large download: toolchain and SDK)"
  cli core install "$CORE_ID"
fi
[ -x "$TOOLCHAIN_DIR/bin/arm-none-eabi-gcc" ] || die "AmebaD toolchain not found in $TOOLCHAIN_DIR"

say "Reconciling the core with Seeed ArduinoCore-ambd @ ${CORE_COMMIT:0:7}"
if [ ! -f "$CORE_DIR/.wio-pinned-core.json" ]; then
  curl -fsSL "https://api.github.com/repos/Seeed-Studio/ArduinoCore-ambd/git/trees/$CORE_COMMIT?recursive=1" \
    -o "$WORK/core-tree.json"
  node "$FW_SRC/tools/build/Prepare-PinnedCore.mjs" --tree "$WORK/core-tree.json" --core "$CORE_DIR" \
    --cache "$WORK/core-blobs" --apply | tail -3
fi
python3 -I - "$CORE_DIR/.wio-pinned-core.json" "$CORE_COMMIT" <<'EOF'
import json, sys
d = json.load(open(sys.argv[1]))
sys.exit(0 if d.get("status") == "verified" and d.get("commit") == sys.argv[2] else "core marker is not verified")
EOF

say "Mbed TLS $MBEDTLS_VERSION (SHA-256 checked)"
archive="$TLS_OUT/mbedtls-$MBEDTLS_VERSION.tar.bz2"
[ -f "$archive" ] || curl -fsSL --retry 3 -o "$archive" "$MBEDTLS_URL"
echo "$MBEDTLS_SHA256  $archive" | sha256sum -c --quiet - || { rm -f "$archive"; die "Mbed TLS SHA-256 mismatch"; }

say "Building the private Mbed TLS library"
node "$FW_SRC/tools/tls/build.mjs" --toolchain "$TOOLCHAIN_DIR/bin" --core "$CORE_DIR" --out "$TLS_OUT" --archive "$archive"

say "Setup done. Next: make build"
