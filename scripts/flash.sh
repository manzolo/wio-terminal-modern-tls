#!/usr/bin/env bash
# Write the images to the Wio Terminal's RTL8720DN with Seeed's official ambd_flash_tool.
#   scripts/flash.sh            the images built by 'make build'
#   scripts/flash.sh --official the stock 2.1.3 images shipped with ambd_flash_tool (to go back)
# The tool temporarily replaces the SAMD51 sketch with a USB-serial bridge: upload your sketch again afterwards.
# No 'erase' step: the PR's documentation says not to erase for an ordinary update.
source "$(dirname "$0")/common.sh"

need python3 "your distribution's package"
mode="${1:-}"
clone_at "$FLASH_TOOL_REPO" "$FLASH_TOOL_COMMIT" "$FLASH_TOOL"
if [ ! -x "$FLASH_VENV/bin/python" ]; then
  # ambd_flash_tool would 'pip3 install' its dependencies into the system Python: give it a venv instead.
  python3 -m venv "$FLASH_VENV"
  "$FLASH_VENV/bin/pip" install -q click colorama pyserial
fi

if [ "$mode" = "--official" ]; then
  dir="$FLASH_TOOL/firmware"
  what="the OFFICIAL Seeed 2.1.3 firmware"
else
  dir="$IMAGES"
  [ -f "$dir/manifest.txt" ] || die "no images: run 'make build' first"
  what="the modern-TLS firmware $FW_VERSION"
fi
for n in km0_boot_all.bin km4_boot_all.bin km0_km4_image2.bin; do [ -f "$dir/$n" ] || die "missing $dir/$n"; done

lsusb 2>/dev/null | grep -qi '2886:' || die "no Wio Terminal on USB (Seeed 2886:xxxx)"
echo
echo "About to write $what to the Wio Terminal's Wi-Fi chip."
echo "Keep the USB cable connected until it says Success (about a minute)."
if [ "${YES:-}" != "1" ]; then
  read -rp "Type FLASH to continue: " answer
  [ "$answer" = "FLASH" ] || die "cancelled"
fi
# The tool looks for its firmware/ folder in the current directory.
cd "$FLASH_TOOL"
out=$("$FLASH_VENV/bin/python" -I ambd_flash_tool.py flash --dir "$dir" 2>&1 | tee /dev/stderr | tail -5)
grep -q "Success" <<<"$out" || die "the flashing tool did not report Success"
say "Done. Upload your sketch again (the SAMD51 now runs the flashing bridge)."
