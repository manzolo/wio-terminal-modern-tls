# Wio Terminal: firmware Wi-Fi con TLS moderno (HTTPS), compilato su Linux

[English](README.md) · **Italiano**

[![build](https://github.com/manzolo/wio-terminal-modern-tls/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/manzolo/wio-terminal-modern-tls/actions/workflows/build.yml)

> **Archiviato (2026-11-30).** Questo repository non è più mantenuto: usa il firmware Wi-Fi ufficiale di Seeed
> **[v2.2.0](https://github.com/Seeed-Studio/seeed-ambd-firmware/releases/tag/v2.2.0)**. Resta online, in sola
> lettura, per i link che puntano qui, gli esempi e le note.

> **Novità del 2026-11-30: ora è ufficiale.** Seeed ha accettato la
> [PR #21](https://github.com/Seeed-Studio/seeed-ambd-firmware/pull/21) e la
> [PR #22](https://github.com/Seeed-Studio/seeed-ambd-firmware/pull/22) e ha pubblicato il firmware Wi-Fi
> **[v2.2.0](https://github.com/Seeed-Studio/seeed-ambd-firmware/releases/tag/v2.2.0)**, con lo stesso client TLS
> moderno e le immagini pronte. **Usa quello** (vedi [il firmware ufficiale 2.2.0](#il-firmware-ufficiale-220) qui
> sotto). Questo repository resta come build riproducibile su Linux della PR com'era prima dell'unione, e i suoi
> esempi funzionano con tutti e due i firmware.

> **Non ufficiale.** Né Seeed Studio né Realtek l'hanno fatto, approvato o lo supportano: lo scrivi sul tuo Wio a
> tuo rischio. Tornare al firmware ufficiale è un comando (`make restore-official`), vedi sotto.

## Perché

Il **Wio Terminal** di Seeed va in Wi-Fi attraverso un secondo chip, un **RTL8720DN** di Realtek, che fa girare il
firmware RPC di Seeed. L'ultima versione ufficiale, la **2.1.3 (maggio 2021)**, ha **Mbed TLS 2.4**. Con quella,
l'HTTPS verso i server di oggi non funziona. Anche `https://example.com` dà `-1`, e `WiFiClientSecure` risponde
*«SSL - The connection indicated an EOF»*. In più ogni tentativo blocca lo sketch per circa due minuti.

A ottobre 2026 l'utente GitHub **[coloz](https://github.com/coloz)** ha proposto a Seeed una correzione,
[la PR #21 di seeed-ambd-firmware](https://github.com/Seeed-Studio/seeed-ambd-firmware/pull/21). Aggiunge un client
**Mbed TLS 3.6.7** con TLS 1.2, ECDHE + AES-GCM, SNI e controllo completo del certificato (catena, nome, date).
La versione si chiama `2.1.3-coloz-tls12.1`. Fino al 2026-11-30 **non era stata accettata** e **non aveva binari**; poi Seeed l'ha unita come versione 2.2.0.
Gli strumenti per compilarla e scriverla sono solo per **Windows**.

**Questo repository la compila su Linux con pochi comandi, la scrive sul Wio e verifica che controlli davvero i
certificati.** Il merito del lavoro sul TLS è tutto di coloz. Noi abbiamo scritto gli strumenti per Linux, lo
sketch di verifica e le note sulle trappole che abbiamo trovato, così non ci cadi anche tu.

Cosa ottieni sul Wio:

- HTTPS in **TLS 1.2** (ECDHE-RSA / ECDHE-ECDSA con AES-128/256-GCM), **SNI**, verifica di catena, nome del server e
  date di validità; una CA sbagliata viene **rifiutata**.
- Niente TLS 1.3, cifrari CBC o firme SHA-1 (come nella PR). Quasi tutti i server parlano ancora TLS 1.2.

## Cosa serve

- Linux x86-64 (provato su Ubuntu 25.10), `git`, `curl`, `python3` (con `venv`), **Node.js ≥ 20**, `make`, `g++`
  (solo per `make test`).
- [**arduino-cli**](https://arduino.github.io/arduino-cli/latest/installation/) nel `PATH` (provato con la 1.6.0).
  `make setup` usa una configurazione sua dentro `./work`, quindi il tuo Arduino non viene toccato.
- Circa **2 GB** liberi per `./work` (compilatore + SDK), un cavo USB, il tuo utente nel gruppo `dialout`.

## 1. Compilare il firmware

```sh
git clone https://github.com/manzolo/wio-terminal-modern-tls
cd wio-terminal-modern-tls
make setup     # scarica e verifica tutto in ./work  (la prima volta: qualche minuto)
make build     # compila -> work/firmware/images/{km0_boot_all,km4_boot_all,km0_km4_image2}.bin + manifest.txt
```

Cosa fa `make setup`, passo per passo (niente viene installato nel sistema):

1. scarica il sorgente del firmware della PR al commit esatto `9a7519d`;
2. installa in `./work` il core Realtek AmebaD `realtek:AmebaD@3.0.5` (dall'indice di Seeed);
3. allinea quel core all'`ArduinoCore-ambd` di Seeed al commit `f81bca7`, quello su cui la PR è stata compilata
   e provata. Lo fa lo script della PR, `Prepare-PinnedCore.mjs`, che **controlla ogni file con il suo hash di
   Git** (2424 file);
4. scarica **Mbed TLS 3.6.7** e ne verifica lo **SHA-256**;
5. compila la libreria Mbed TLS privata con `tools/tls/build.mjs` della PR.

`make build` è la traduzione per Linux di `Build-WioWireless.ps1` della PR, con gli stessi controlli:

- i simboli TLS sono collegati;
- l'immagine contiene la versione `2.1.3-coloz-tls12.1` e il cifrario GCM;
- l'immagine sta nei 2 MiB della flash;
- viene scritto un `manifest.txt` con gli SHA-256 delle tre immagini.

Le due immagini di avvio escono identiche byte per byte alle ufficiali 2.1.3. Cambia solo `km0_km4_image2.bin`.

### Riproducibile: controlla le tue immagini

La build è **riproducibile**. Due build da zero in cartelle diverse danno gli stessi byte, e così la build di
GitHub Actions a ogni push. Confronta le tue col riferimento:

```sh
(cd work/firmware/images && sha256sum -c ../../../docs/reference-sha256.txt)
```

I sorgenti vengono compilati da una copia in un percorso fisso, `/tmp/wio-terminal-modern-tls/`, perché i percorsi
dei file finiscono dentro l'immagine. Sono proprio queste le immagini che abbiamo scritto sul Wio e verificato più
sotto.

**Perché niente binari pronti?** Le immagini contengono librerie binarie di Realtek, che non hanno una licenza che
ne permetta la ridistribuzione. Quindi il repository e le sue release pubblicano la ricetta e le impronte, mai i
file `.bin`. `make setup && make build` ci mette un paio di minuti.

## 2. Scriverlo sul Wio

Collega il Wio Terminal, poi:

```sh
make flash     # chiede di scrivere FLASH; non staccare il cavo finché non dice "Success" (circa un minuto)
```

Usa lo strumento ufficiale di Seeed [`ambd_flash_tool`](https://github.com/Seeed-Studio/ambd_flash_tool) (a un
commit fisso), in un ambiente Python separato. Lo strumento prima carica sul SAMD51 un ponte USB-seriale, poi
scrive le tre immagini sull'RTL8720DN. **Non c'è la cancellazione**: la documentazione della PR dice di non farla
per un aggiornamento normale.

**Dopo, ricarica uno sketch**, perché il ponte ha preso il posto del tuo.

## 3. Verificarlo

Prima della prima connessione HTTPS, lo sketch deve dare al chip Wi-Fi **64 byte casuali dal generatore hardware
del SAMD51 e l'ora UTC**, e rifarlo **entro 6 ore** (noi lo facciamo a ogni sincronizzazione NTP). Senza, il
firmware rifiuta il TLS. È voluto: il generatore casuale del vecchio SDK non è abbastanza buono per la
crittografia. I due file che lo fanno vengono dalla PR e sono già in
[`examples/https-check`](examples/https-check).

Installa una volta gli strumenti per il Wio Terminal (con un `arduino-cli` recente):

```sh
arduino-cli config add board_manager.additional_urls https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json
arduino-cli core update-index && arduino-cli core install Seeeduino:samd
arduino-cli lib install "Seeed Arduino rpcWiFi"
```

Poi carica la verifica e leggi la seriale a 115200 baud:

```sh
cp examples/https-check/secrets.h.example examples/https-check/secrets.h   # mettici il tuo Wi-Fi
arduino-cli compile -b Seeeduino:samd:seeed_wio_terminal examples/https-check
arduino-cli upload  -b Seeeduino:samd:seeed_wio_terminal -p /dev/ttyACM0 examples/https-check
```

Atteso (è quello che abbiamo ottenuto il 2026-11-27):

```
wifi firmware: 2.1.3-coloz-tls12.1
provision: 0
right CA (Starfield Root G2): 200
wrong CA (ISRG Root X1): -1        <- rifiutata: il certificato viene controllato davvero
right CA again: 200
done
```

### Nel tuo sketch

Le righe sono quelle del [README in inglese](README.md#using-it-in-your-own-sketch). L'importante è
`supportsVersion()`: **la chiamata di preparazione non va mai mandata al firmware ufficiale**, che non conosce quel
metodo RPC.

## Tornare al firmware ufficiale

```sh
make restore-official   # riscrive le immagini 2.1.3 ufficiali che vengono con ambd_flash_tool
```

Poi carica uno sketch che **non** chiami il metodo di preparazione: il firmware ufficiale non lo conosce.

## Il firmware ufficiale 2.2.0

Dal 2026-11-30 Seeed distribuisce il client TLS moderno in una sua release. Servono solo le immagini e lo strumento
di Seeed per scriverle, niente compilazione:

```sh
curl -LO https://github.com/Seeed-Studio/seeed-ambd-firmware/releases/download/v2.2.0/20261130-seeed-ambd-firmware-rpc-v2.2.0.zip
mkdir v2.2.0 && unzip 20261130-seeed-ambd-firmware-rpc-v2.2.0.zip -d v2.2.0
(cd v2.2.0 && sha256sum -c SHA256SUMS)
git clone https://github.com/Seeed-Studio/ambd_flash_tool && cd ambd_flash_tool
python3 ambd_flash_tool.py flash --dir ../v2.2.0      # cavo collegato finché non dice "Success"
```

Dopo, `rpc_system_version()` risponde `2.2.0`. La preparazione non cambia (entropia + ora UTC, da rinnovare entro 6
ore, vedi [3. Verificarlo](#3-verificarlo)), e nemmeno i file per lo sketch: quelli di Seeed sono in
[`tools/host/`](https://github.com/Seeed-Studio/seeed-ambd-firmware/tree/v2.2.0/tools/host) e cambia solo la
versione che accettano. Quelli dei nostri esempi accettano sia `2.2.0` sia `2.1.3-coloz-tls12.1`. Il repository di
Seeed compila anche da sé le immagini su Linux (`bash ci/build-firmware.sh`).

Provato sul nostro Wio Terminal il 2026-11-30: le impronte di `SHA256SUMS` tornano, la scrittura dice `Success` e
`examples/https-check` risponde:

```
wifi firmware: 2.2.0
provision: 0
right CA (Starfield Root G2): 200
wrong CA (ISRG Root X1): -1
right CA again: 200
done
```

Le due immagini di boot della 2.2.0 sono identiche byte per byte alle ufficiali 2.1.3 e alle nostre;
`km0_km4_image2.bin` è diversa (versione e percorsi della build). Come dicono le note della release, la 2.2.0
**rifiuta** una connessione HTTPS senza CA (o PSK) invece di collegarsi senza autenticare il server: metti sempre una CA.

## Sicurezza

Prima di scriverlo sul Wio abbiamo fatto leggere la diff della PR a un revisore separato, per cercare qualunque
cosa vada oltre quello che dichiara:

- **Rete:** nessuna connessione di sua iniziativa. L'unico socket è quello chiesto dallo sketch.
- **Credenziali:** nessun accesso a SSID o password del Wi-Fi.
- **Nuovo metodo RPC:** un array fisso di 64 byte più un'ora a 32 bit. Non può leggere memoria né eseguire codice.
- **Certificati:** la verifica è obbligatoria quando c'è una CA.
- **Punto debole noto, modalità PSK:** con `setPreSharedKey()` senza CA, l'elenco dei cifrari non è limitato a
  quelli PSK, quindi il server non viene autenticato. **Usa una CA, non il PSK.**
- **Non controllabili:** le librerie binarie di Realtek. Sono le stesse del firmware ufficiale.

## Trappole che abbiamo trovato

- **Virgolette nei percorsi.** `arduino-cli` passa `build.extra_flags` al compilatore così com'è, quindi
  `-I"percorso"` diventa un percorso con le virgolette dentro: `elog.h: No such file or directory`.
- **Lista delle librerie da riga di comando.** Passata con `--build-property`, `compiler.ameba.ar.list` resta un
  solo argomento e le ultime due librerie si incollano. `build.sh` la scrive invece in `platform.local.txt`.
- **Fine riga di Windows.** `platform.txt` del core ha fine riga CRLF: il `\r` va tolto, o `platform.local.txt` si
  rompe.
- **`build.extra_flags` in `platform.local.txt` non conta**, perché vince `boards.txt`. Va lasciato sulla riga di
  comando.
- **La chiavetta del bootloader.** Il disco UF2 del bootloader (`CURRENT.UF2`) può comparire con 0 byte e non
  aprirsi. Il caricamento con `arduino-cli` (bossac sulla seriale) funziona lo stesso.
- **Una porta per tutti.** `/dev/ttyACM0` è lo stesso nome che prendono altri strumenti USB (tinySA, NanoVNA,
  Flipper…): collegane uno alla volta, o usa `/dev/serial/by-id/`.

## Esempio: cruscotto per la stazione radioamatoriale

[`examples/ham-dashboard`](examples/ham-dashboard) è il motivo per cui l'abbiamo fatto. Ha tre pagine:

- **STATION:** ora locale, **UTC**, nominativo e locatore.
- **SOLAR:** dati solari e condizioni delle bande HF da [hamqsl.com](https://www.hamqsl.com/) (N0NBH), in HTTPS
  verificato.
- **CHANNELS:** i canali della tua radio, generati da un JSON con `tools/gen_channels.py`.

Modifica `config.h` (nominativo, locatore, fuso orario). `make test` fa girare i test sul PC: i conti su fuso e ora
legale, il lettore dell'XML di hamqsl (su una risposta vera salvata e su copie rovinate apposta) e il generatore dei
canali.

## Riconoscimenti

- **[coloz](https://github.com/coloz)**: il client TLS moderno, il metodo RPC di preparazione, i file per lo sketch
  e gli strumenti originali per Windows
  ([PR #21](https://github.com/Seeed-Studio/seeed-ambd-firmware/pull/21), accettata da Seeed il 2026-11-30 e
  pubblicata come v2.2.0: usa quella).
- **Seeed Studio**: il firmware RPC e la sua release v2.2.0, `ambd_flash_tool`, i core Arduino.
- Chi sviluppa **Mbed TLS**. **N0NBH** per i dati solari.

Parti di terzi e licenze: [NOTICE.md](NOTICE.md). Il codice di questo repository: [MIT](LICENSE).
