#!/usr/bin/env bash
# Build the three RTL8720DN images. Linux port of tools/build/Build-WioWireless.ps1 from the PR, with the same
# checks: verified core, private TLS archive present, TLS symbols linked, version and GCM suite inside the image,
# size within the 2 MiB layout, SHA-256 manifest. It never touches the device.
source "$(dirname "$0")/common.sh"

[ -f "$CORE_DIR/.wio-pinned-core.json" ] || die "run 'make setup' first"
GCC="$TOOLCHAIN_DIR/bin/arm-none-eabi-gcc"; NM="$TOOLCHAIN_DIR/bin/arm-none-eabi-nm"
for f in "$GCC" "$NM" "$CORE_DIR/platform.txt" "$TLS_OUT/lib_wio_mbedtls367.a"; do [ -f "$f" ] || die "missing: $f"; done

# platform.txt has CRLF line endings: strip the \r or the list breaks in the middle.
archives=$(grep -m1 '^compiler.ameba.ar.list=' "$CORE_DIR/platform.txt" | tr -d '\r' | cut -d= -f2-)
[ -n "$archives" ] || die "SDK archive list not found in platform.txt"
archives="$archives \"$TLS_OUT/lib_wio_mbedtls367.a\""
# Include paths without quotes: arduino-cli passes them to the compiler verbatim.
# The sources are compiled from a COPY at a fixed path: source and header paths end up inside the image
# (__FILE__), so a fixed path makes the build reproducible whatever ./work is. A symlink is not enough:
# arduino-cli resolves it back to the real path.
STABLE=/tmp/wio-terminal-modern-tls/seeed-ambd-firmware
rm -rf "$STABLE"; mkdir -p "$STABLE"
(cd "$FW_SRC" && git archive HEAD) | tar -x -C "$STABLE"
extra=""
for d in src/easylogger src/easylogger/inc src/ble src/wifi src/esp_lib src/erpc src/erpc_shim src/mDNS; do
  extra="$extra -I$STABLE/$d"
done
extra="$extra -I$TLS_OUT/include"

# The archive list goes into platform.local.txt: passed with --build-property, arduino-cli keeps the whole value
# as a single argument and the last two archives get glued together.
printf 'compiler.ameba.ar.list=%s\n' "$archives" > "$CORE_DIR/platform.local.txt"

# The vendor postbuild writes images into its own tools directory: work on a private copy.
rm -rf "$FW_OUT/image-tools"; mkdir -p "$FW_OUT/objects"
cp -a "$TOOLS_DIR" "$FW_OUT/image-tools"
rm -f "$FW_OUT/image-tools"/{km0_boot_all,km4_boot_all,km0_km4_image2}.bin

say "Compiling the firmware (log: $FW_OUT/compile.log)"
if ! cli compile --fqbn realtek:AmebaD:ameba_rtl8721d --build-path "$FW_OUT/objects" --verbose --clean \
    --build-property "build.extra_flags=$extra" \
    --build-property "runtime.tools.ameba_d_tools.path=$FW_OUT/image-tools" \
    "$STABLE" > "$FW_OUT/compile.log" 2>&1; then
  tail -40 "$FW_OUT/compile.log"; die "compilation failed, see $FW_OUT/compile.log"
fi

"$NM" -g "$FW_OUT/objects/application.axf" > "$FW_OUT/symbols.txt"
for s in wio_mbedtls_ssl_handshake wio_mbedtls_gcm_crypt_and_tag wio_tls_provision; do
  grep -qE "\b[Tt] $s\$" "$FW_OUT/symbols.txt" || die "TLS symbol missing from the firmware: $s"
done

mkdir -p "$IMAGES"
for n in km0_boot_all.bin km4_boot_all.bin km0_km4_image2.bin; do
  [ -f "$FW_OUT/image-tools/$n" ] || die "postbuild image missing: $n"
  cp "$FW_OUT/image-tools/$n" "$IMAGES/$n"
  size=$(stat -c %s "$IMAGES/$n")
  [ "$size" -ge 1024 ] || die "image too small: $n ($size bytes)"
done
[ "$(stat -c %s "$IMAGES/km0_km4_image2.bin")" -le $((2*1024*1024 - 0x6000)) ] || die "image exceeds the 2 MiB layout"
for t in "$FW_VERSION" TLS-ECDHE-RSA-WITH-AES-128-GCM-SHA256; do
  grep -aq "$t" "$IMAGES/km0_km4_image2.bin" || die "image does not contain '$t' (stale postbuild output?)"
done

{
  echo "hardware: Wio Terminal / RTL8720DN"
  echo "firmwareVersion: $FW_VERSION"
  echo "firmwareSource: $FW_REPO @ $FW_COMMIT"
  echo "sdk: $CORE_ID reconciled with Seeed-Studio/ArduinoCore-ambd @ $CORE_COMMIT"
  echo "mbedtls: $MBEDTLS_VERSION ($MBEDTLS_SHA256)"
  echo "compiler: $("$GCC" --version | head -1)"
  echo "builtAtUtc: $(date -u +%FT%TZ)"
  echo "files:"
  (cd "$IMAGES" && sha256sum km0_boot_all.bin km4_boot_all.bin km0_km4_image2.bin | sed 's/^/  /')
} > "$IMAGES/manifest.txt"
cat "$IMAGES/manifest.txt"
say "Images ready in $IMAGES. Next: make flash"
