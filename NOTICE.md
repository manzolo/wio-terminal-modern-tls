# Third-party work

This repository contains **build and flashing scripts, documentation and examples** only. It does **not**
redistribute firmware images, the Realtek SDK, the toolchain or Mbed TLS: `make setup` downloads them from their
official sources and checks them (pinned Git commits, Git object hashes, SHA-256).

| Component | Where it comes from | License |
|---|---|---|
| Modern-TLS RPC firmware (`2.1.3-coloz-tls12.1`) | [coloz/seeed-ambd-firmware](https://github.com/coloz/seeed-ambd-firmware) @ `9a7519d`, proposed to Seeed as [PR #21](https://github.com/Seeed-Studio/seeed-ambd-firmware/pull/21), merged on 2026-11-30 (v2.2.0); `WioTlsBootstrap.h` changed only to also accept the version `2.2.0` | MIT |
| Original RPC firmware | [Seeed-Studio/seeed-ambd-firmware](https://github.com/Seeed-Studio/seeed-ambd-firmware) | MIT |
| `examples/*/WioTlsBootstrap.h`, `WioSamd51Entropy.h` | copied unchanged from the PR above (`tools/host/`) | MIT (repository license) |
| `scripts/build.sh` | Linux port of the PR's `tools/build/Build-WioWireless.ps1` | MIT |
| Realtek AmebaD Arduino core, SDK, toolchain | Seeed package index + [Seeed-Studio/ArduinoCore-ambd](https://github.com/Seeed-Studio/ArduinoCore-ambd) @ `f81bca7`; contains Realtek binary libraries | vendor terms (no license file in the repository): **downloaded, never redistributed here** |
| Mbed TLS 3.6.7 | [Mbed-TLS/mbedtls](https://github.com/Mbed-TLS/mbedtls) release archive | Apache-2.0 OR GPL-2.0-or-later |
| `ambd_flash_tool` | [Seeed-Studio/ambd_flash_tool](https://github.com/Seeed-Studio/ambd_flash_tool) @ `de56db9` | downloaded, never redistributed here |
| Solar data | [hamqsl.com](https://www.hamqsl.com/) by Paul Herrman, N0NBH, fetched at run time by the example | courtesy of N0NBH |
| Root certificates in `root_cas.h` | Starfield Root Certificate Authority - G2, ISRG Root X1 (public CA certificates) | public |
