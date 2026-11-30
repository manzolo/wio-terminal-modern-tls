# Wio Terminal: modern TLS (HTTPS) Wi-Fi firmware, built on Linux

**English** · [Italiano](README.it.md)

[![build](https://github.com/manzolo/wio-terminal-modern-tls/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/manzolo/wio-terminal-modern-tls/actions/workflows/build.yml)

> **Archived (2026-11-30).** This repository is no longer maintained: use Seeed's official Wi-Fi firmware
> **[v2.2.0](https://github.com/Seeed-Studio/seeed-ambd-firmware/releases/tag/v2.2.0)**. It stays online, read-only,
> for the links that point here, the examples and the notes.

> **Update, 2026-11-30: it is official now.** Seeed merged
> [PR #21](https://github.com/Seeed-Studio/seeed-ambd-firmware/pull/21) and
> [PR #22](https://github.com/Seeed-Studio/seeed-ambd-firmware/pull/22) and published the Wi-Fi firmware
> **[v2.2.0](https://github.com/Seeed-Studio/seeed-ambd-firmware/releases/tag/v2.2.0)**, with the same modern TLS
> client and ready-made images. **Use that** (see [the official firmware 2.2.0](#the-official-firmware-220) below).
> This repository stays as a reproducible Linux build of the PR as it was before the merge, and its examples work
> with both firmwares.

> **Unofficial.** Not made, endorsed or supported by Seeed Studio or Realtek. You flash it at your own risk.
> Going back to the official firmware is one command (`make restore-official`), see below.

## Why

The Seeed **Wio Terminal** reaches Wi-Fi through its second chip, a Realtek **RTL8720DN**, running Seeed's RPC
firmware. The latest official release, **2.1.3 (May 2021)**, carries **Mbed TLS 2.4**. With it, HTTPS to today's
servers simply fails. Even `https://example.com` returns `-1`, and `WiFiClientSecure` reports
*"SSL - The connection indicated an EOF"*. Each attempt also blocks the sketch for about two minutes.

In October 2026 GitHub user **[coloz](https://github.com/coloz)** proposed a fix to Seeed,
[seeed-ambd-firmware PR #21](https://github.com/Seeed-Studio/seeed-ambd-firmware/pull/21). It adds a private
**Mbed TLS 3.6.7** client with TLS 1.2, ECDHE + AES-GCM, SNI and full certificate checks (chain, host name, dates).
Version string: `2.1.3-coloz-tls12.1`. Until 2026-11-30 it was **not merged** and shipped **no binaries**; Seeed then merged it as version 2.2.0.
Its build and flash tooling is for **Windows** only.

**This repository builds that firmware on Linux with a few commands, flashes it, and checks that it really
verifies certificates.** All the credit for the TLS work goes to coloz. We wrote the Linux tooling, the
verification sketch and the notes on the pitfalls we hit, so you don't have to hit them again.

What you get on the Wio Terminal:

- HTTPS with **TLS 1.2** (ECDHE-RSA / ECDHE-ECDSA with AES-128/256-GCM), **SNI**, verification of chain, host name
  and validity dates; a wrong CA is **rejected**.
- No TLS 1.3, no CBC suites, no SHA-1 signatures (as in the PR). Most servers still speak TLS 1.2.

## Requirements

- Linux x86-64 (tested on Ubuntu 25.10), `git`, `curl`, `python3` (with `venv`), **Node.js ≥ 20**, `make`, `g++`
  (only for `make test`).
- [**arduino-cli**](https://arduino.github.io/arduino-cli/latest/installation/) in your `PATH` (tested with 1.6.0).
  `make setup` uses its own isolated configuration under `./work`, so your Arduino setup is not touched.
- About **2 GB** of disk in `./work` (toolchain + SDK), a USB cable, your user in the `dialout` group.

## 1. Build the firmware

```sh
git clone https://github.com/manzolo/wio-terminal-modern-tls
cd wio-terminal-modern-tls
make setup     # download + verify everything into ./work  (first time: several minutes)
make build     # compile -> work/firmware/images/{km0_boot_all,km4_boot_all,km0_km4_image2}.bin + manifest.txt
```

What `make setup` does, step by step (nothing is installed system-wide):

1. clones the PR's firmware source at the exact commit `9a7519d`;
2. installs the Realtek AmebaD core `realtek:AmebaD@3.0.5` (Seeed's package index) into `./work`;
3. reconciles that core with Seeed's `ArduinoCore-ambd` at commit `f81bca7`, the one the PR was built and
   tested against. The PR's own script `Prepare-PinnedCore.mjs` checks **every file against its Git hash**
   (2424 files);
4. downloads **Mbed TLS 3.6.7** and checks its **SHA-256**;
5. builds the private Mbed TLS library with the PR's `tools/tls/build.mjs`.

`make build` is a Linux port of the PR's `Build-WioWireless.ps1`, with the same checks:

- the TLS symbols are linked;
- the image contains the version `2.1.3-coloz-tls12.1` and the GCM cipher suite;
- the image fits the 2 MiB flash layout;
- a `manifest.txt` with the SHA-256 of the three images is written.

The two boot images come out byte-identical to the official 2.1.3 ones. Only `km0_km4_image2.bin` changes.

### Reproducible: check your images

The build is **reproducible**. Two builds from scratch in different folders give the same bytes, and so does the
GitHub Actions build on every push. Compare yours with the reference:

```sh
(cd work/firmware/images && sha256sum -c ../../../docs/reference-sha256.txt)
```

The sources are compiled from a copy at a fixed path, `/tmp/wio-terminal-modern-tls/`, because file paths end
up inside the image. These exact images are the ones we flashed and verified below.

**Why no ready-made binaries?** The images contain Realtek's binary libraries, which come with no license that
allows redistribution. So this repository and its releases publish the recipe and the hashes, never the
`.bin` files. `make setup && make build` takes a couple of minutes.

## 2. Flash it

Plug in the Wio Terminal, then:

```sh
make flash     # asks you to type FLASH; keep the cable connected until "Success" (about a minute)
```

This uses Seeed's official [`ambd_flash_tool`](https://github.com/Seeed-Studio/ambd_flash_tool) (pinned commit),
run in a private Python venv. The tool first loads a USB-to-serial bridge onto the SAMD51, then writes the three
images to the RTL8720DN. There is **no erase step**: the PR's documentation says not to erase for an ordinary
update.

**After flashing, upload a sketch again**, because the bridge replaced yours.

## 3. Verify it

Your sketch has to give the Wi-Fi chip **64 random bytes from the SAMD51 hardware RNG and the current UTC time**
before the first HTTPS connection, and do it again **within 6 hours** (we do it after every NTP sync). Without
them the firmware refuses TLS. That is deliberate: the old SDK's random generator is not good enough for
cryptography. The two headers that do it come from the PR and are already in
[`examples/https-check`](examples/https-check).

Install the Wio Terminal tools once (any recent `arduino-cli`):

```sh
arduino-cli config add board_manager.additional_urls https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json
arduino-cli core update-index && arduino-cli core install Seeeduino:samd
arduino-cli lib install "Seeed Arduino rpcWiFi"
```

Then upload the check and read the serial port at 115200 baud:

```sh
cp examples/https-check/secrets.h.example examples/https-check/secrets.h   # put your Wi-Fi in it
arduino-cli compile -b Seeeduino:samd:seeed_wio_terminal examples/https-check
arduino-cli upload  -b Seeeduino:samd:seeed_wio_terminal -p /dev/ttyACM0 examples/https-check
```

Expected (this is what we got on 2026-11-27):

```
wifi firmware: 2.1.3-coloz-tls12.1
provision: 0
right CA (Starfield Root G2): 200
wrong CA (ISRG Root X1): -1        <- rejected: the certificate really is checked
right CA again: 200
done
```

### Using it in your own sketch

```cpp
#include <erpc/rpc_system.h>
#include <erpc/erpc_port.h>
#include "WioTlsBootstrap.h"
#include "WioSamd51Entropy.h"

// after Wi-Fi is up and you have UTC (e.g. from NTP); repeat at least every 6 hours
char *v = rpc_system_version();
uint8_t seed[64] = {};
bool ok = wio_tls_bootstrap::supportsVersion(v) && wio_tls_bootstrap::samd51Entropy(seed) &&
          wio_tls_bootstrap::provision(v, seed, utcEpoch) == 0;
wio_tls_bootstrap::clearEntropy(seed, sizeof seed);
if (v) erpc_free(v);
// then: HTTPClient http; http.begin(url, rootCaPem); http.GET();  (a CA is mandatory)
```

`supportsVersion()` matters: **never send the provisioning call to the stock firmware**, because it does not
know that RPC method.

## Going back to the official firmware

```sh
make restore-official   # writes the stock 2.1.3 images shipped with ambd_flash_tool
```

Then upload a sketch that does **not** call the provisioning method (stock firmware does not know it).

## The official firmware 2.2.0

Since 2026-11-30 Seeed ships the modern TLS client in its own release. You only need the images and Seeed's
flashing tool, no build:

```sh
curl -LO https://github.com/Seeed-Studio/seeed-ambd-firmware/releases/download/v2.2.0/20261130-seeed-ambd-firmware-rpc-v2.2.0.zip
mkdir v2.2.0 && unzip 20261130-seeed-ambd-firmware-rpc-v2.2.0.zip -d v2.2.0
(cd v2.2.0 && sha256sum -c SHA256SUMS)
git clone https://github.com/Seeed-Studio/ambd_flash_tool && cd ambd_flash_tool
python3 ambd_flash_tool.py flash --dir ../v2.2.0      # keep the cable connected until "Success"
```

`rpc_system_version()` then reports `2.2.0`. The provisioning step is unchanged (entropy + UTC time, renewed
within 6 hours, see [3. Verify it](#3-verify-it)), and so are the headers: Seeed's copies are in
[`tools/host/`](https://github.com/Seeed-Studio/seeed-ambd-firmware/tree/v2.2.0/tools/host) and the only
difference is the version they accept. The ones in our examples accept both `2.2.0` and `2.1.3-coloz-tls12.1`.
Seeed's repository also builds the images on Linux itself (`bash ci/build-firmware.sh`).

Tested on our Wio Terminal on 2026-11-30: the release's `SHA256SUMS` match, the flash reports `Success`, and
`examples/https-check` gives:

```
wifi firmware: 2.2.0
provision: 0
right CA (Starfield Root G2): 200
wrong CA (ISRG Root X1): -1
right CA again: 200
done
```

The two boot images of 2.2.0 are byte-identical to the official 2.1.3 ones and to ours; `km0_km4_image2.bin` differs
(version string and build paths). As its release notes say, 2.2.0 **refuses** an HTTPS connection with no CA (or PSK)
instead of connecting unauthenticated: always set a CA.

## Security notes

Before flashing, we had the PR's diff read by a separate reviewer, looking for anything beyond what it claims:

- **Network:** no connections of its own. The only socket is the one your sketch asks for.
- **Credentials:** no access to the Wi-Fi SSID or password.
- **New RPC method:** a fixed 64-byte array plus a 32-bit time. It cannot read memory or run code.
- **Certificates:** verification is enforced whenever a CA is set.
- **Known weak spot, PSK mode:** with `setPreSharedKey()` and no CA, the cipher-suite list is not restricted to
  PSK suites, so the server is not authenticated. **Use a CA, not PSK.**
- **Not reviewable:** the Realtek binary libraries. They are the same ones as in the official firmware.

The time you provide is trusted for certificate dates. Plain NTP is not authenticated, so this is no worse
than any other NTP-based device.

## Pitfalls we hit (so you don't)

- **Quotes in include paths.** `arduino-cli` passes `build.extra_flags` to the compiler verbatim, so `-I"path"`
  becomes a path with literal quotes: `elog.h: No such file or directory`.
- **Archive list on the command line.** Overriding `compiler.ameba.ar.list` with `--build-property` keeps the
  whole value as one argument, and the last two archives get glued together. `build.sh` writes it to
  `platform.local.txt` instead.
- **CRLF.** The core's `platform.txt` has CRLF line endings: strip the `\r`, or `platform.local.txt` breaks.
- **`build.extra_flags` in `platform.local.txt` does nothing**, because `boards.txt` wins. Keep it on the command
  line.
- **The UF2 drive.** The Wio's bootloader mass-storage drive (`CURRENT.UF2`) may show up as 0 bytes and never
  mount. Uploading through `arduino-cli` (bossac over serial) still works.
- **Shared serial port.** `/dev/ttyACM0` is the same name other USB-CDC tools get (tinySA, NanoVNA, Flipper…):
  plug in one device at a time, or use `/dev/serial/by-id/`.

## Example: a ham radio station dashboard

[`examples/ham-dashboard`](examples/ham-dashboard) is what we built it for. It has three pages:

- **STATION:** local time, **UTC**, callsign and locator.
- **SOLAR:** solar data and HF band conditions from [hamqsl.com](https://www.hamqsl.com/) (N0NBH), fetched over
  verified HTTPS.
- **CHANNELS:** your radio's memories, generated from a JSON file by `tools/gen_channels.py`.

Edit `config.h` (callsign, locator, time zone). `make test` runs its unit tests on the PC: the time zone and
summer time math, the hamqsl XML parser (against a real saved answer and deliberately broken copies), and the
channel generator.

## Credits

- **[coloz](https://github.com/coloz)**: the modern TLS client, the RPC provisioning extension, the host headers
  and the original Windows tooling
  ([PR #21](https://github.com/Seeed-Studio/seeed-ambd-firmware/pull/21), merged by Seeed on 2026-11-30 and released
  as v2.2.0: prefer that).
- **Seeed Studio**: the RPC firmware and its v2.2.0 release, `ambd_flash_tool`, the Arduino cores.
- **Mbed TLS** contributors. **N0NBH** for the solar data.

Third-party details and licenses: [NOTICE.md](NOTICE.md). This repository's own code: [MIT](LICENSE).
