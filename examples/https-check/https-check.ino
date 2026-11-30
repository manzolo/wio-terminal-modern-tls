// https-check — proves that the modern-TLS Wi-Fi firmware really verifies certificates.
// Expected on the serial monitor (115200 baud):
//   wifi firmware: 2.2.0               (or 2.1.3-coloz-tls12.1 with this repository's build)
//   provision: 0
//   right CA (Starfield Root G2): 200
//   wrong CA (ISRG Root X1): -1        <- must FAIL: hamqsl.com is not signed by Let's Encrypt
//   right CA again: 200                <- the client recovers after a rejected handshake
// With the stock 2.1.3 firmware it prints the version and stops: the provisioning call must not be sent to it.
#include <rpcWiFi.h>
#include <WiFiUdp.h>
#include <HTTPClient.h>
#include <erpc/rpc_system.h>
#include <erpc/erpc_port.h>
#include "secrets.h"
#include "root_cas.h"
#include "wio_time.h"
#include "WioTlsBootstrap.h"
#include "WioSamd51Entropy.h"

static const char *URL = "https://www.hamqsl.com/solarxml.php";
WiFiUDP udp;

int64_t ntpUtc() {
  uint8_t pk[48] = {0};
  pk[0] = 0x1B;
  udp.begin(2390);
  udp.beginPacket("pool.ntp.org", 123);
  udp.write(pk, 48);
  udp.endPacket();
  unsigned long t = millis();
  while (millis() - t < 3000) {
    if (udp.parsePacket() >= 48) {
      udp.read(pk, 48);
      udp.stop();
      return unixFromNtp((uint32_t)pk[40] << 24 | (uint32_t)pk[41] << 16 | (uint32_t)pk[42] << 8 | pk[43]);
    }
    delay(10);
  }
  udp.stop();
  return -1;
}

void get(const char *label, const char *ca) {
  HTTPClient http;
  http.setTimeout(10000);
  int code = http.begin(URL, ca) ? http.GET() : -99;
  Serial.print(label); Serial.print(": "); Serial.println(code);
  http.end();
}

void setup() {
  Serial.begin(115200);
  while (!Serial) {}
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(250);

  char *version = rpc_system_version();
  Serial.print("wifi firmware: "); Serial.println(version ? version : "?");
  if (!wio_tls_bootstrap::supportsVersion(version)) {
    Serial.println("not the modern-TLS firmware: stopping here");
    if (version) erpc_free(version);
    return;
  }
  int64_t utc = ntpUtc();
  uint8_t seed[64] = {};
  int32_t r = utc > 0 && wio_tls_bootstrap::samd51Entropy(seed)
                  ? wio_tls_bootstrap::provision(version, seed, (uint32_t)utc) : -1;
  wio_tls_bootstrap::clearEntropy(seed, sizeof seed);
  erpc_free(version);
  Serial.print("provision: "); Serial.println(r);

  get("right CA (Starfield Root G2)", CA_STARFIELD_G2);
  get("wrong CA (ISRG Root X1)", CA_ISRG_ROOT_X1);
  get("right CA again", CA_STARFIELD_G2);
  Serial.println("done");
}

void loop() {}
