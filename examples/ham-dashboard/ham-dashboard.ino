// ham-dashboard — a radio amateur's station dashboard for the Seeed Wio Terminal.
// Pages: STATION (local time and UTC for the log), SOLAR (hamqsl.com / N0NBH over HTTPS), CHANNELS (your radio).
// Top buttons: left = station, middle = solar, right = channels. Joystick: left/right = page, up/down = scroll
// channels, press = refresh now. Needs the modern-TLS Wi-Fi firmware (Seeed 2.2.0, or 2.1.3-coloz-tls12.1) for the SOLAR page;
// with the stock firmware that page says so and never blocks.
// Edit config.h; put your Wi-Fi in secrets.h (copy secrets.h.example); channels.h comes from tools/gen_channels.py.
#include <rpcWiFi.h>
#include <WiFiUdp.h>
#include <HTTPClient.h>
#include <TFT_eSPI.h>
#include <erpc/rpc_system.h>
#include <erpc/erpc_port.h>
#include "config.h"
#include "secrets.h"
#include "wio_time.h"
#include "hamqsl.h"
#include "channels.h"
#include "root_cas.h"
#include "WioTlsBootstrap.h"
#include "WioSamd51Entropy.h"

static const unsigned long EVERY_30_MIN = 30UL * 60 * 1000, RETRY = 5UL * 60 * 1000;
static const char *DAYS[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const char *MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static const char *PAGE_NAMES[] = {"STATION", "SOLAR", "CHANNELS"};

TFT_eSPI tft;
TFT_eSprite digits = TFT_eSprite(&tft);
WiFiUDP udp;

int page = 0;
bool redraw = true;
int64_t unixAtSync = 0;
unsigned long millisAtSync = 0, lastTimeTry = 0, lastSolarTry = 0, millisSolar = 0;
bool timeOk = false, solarOk = false, timeTried = false, solarTried = false, tlsReady = false;
SolarData solar;
String solarError = "", wifiFirmware = "";
int firstChannel = 0, selected = 0, shownSecond = -1;

// ---- network ----
bool connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) delay(250);
  Serial.println(WiFi.status() == WL_CONNECTED ? "wifi: connected" : "wifi: not connected");
  return WiFi.status() == WL_CONNECTED;
}

int64_t askNtp(const char *server) {
  uint8_t pk[48] = {0};
  pk[0] = 0x1B;  // NTP v3, client
  udp.begin(2390);
  if (!udp.beginPacket(server, 123)) { udp.stop(); return -1; }
  udp.write(pk, sizeof pk);
  udp.endPacket();
  unsigned long t = millis();
  while (millis() - t < 2000) {
    if (udp.parsePacket() >= 48) {
      udp.read(pk, 48);
      udp.stop();
      uint32_t s = (uint32_t)pk[40] << 24 | (uint32_t)pk[41] << 16 | (uint32_t)pk[42] << 8 | pk[43];
      if (s == 0) return -1;
      if (pk[44] >= 0x80) s++;  // round the fraction
      return unixFromNtp(s);
    }
    delay(10);
  }
  udp.stop();
  return -1;
}

// Gives the Wi-Fi chip 64 fresh bytes from the SAMD51 hardware RNG and the current UTC: the modern-TLS firmware
// refuses TLS without them. Valid for 6 hours; repeated after every NTP sync (30 min). Skipped on other firmware.
void provisionTls(int64_t utc) {
  char *v = rpc_system_version();
  wifiFirmware = v ? String(v) : String("?");
  uint8_t seed[64] = {};
  bool ok = wio_tls_bootstrap::supportsVersion(v) && wio_tls_bootstrap::samd51Entropy(seed);
  int32_t r = ok ? wio_tls_bootstrap::provision(v, seed, (uint32_t)utc) : -1;
  wio_tls_bootstrap::clearEntropy(seed, sizeof seed);
  if (v) erpc_free(v);
  tlsReady = ok && r == 0;
  Serial.print("tls: wifi firmware "); Serial.print(wifiFirmware);
  Serial.println(tlsReady ? ", ready" : ", not ready");
}

void syncTime() {
  lastTimeTry = millis();
  timeTried = true;
  if (!connectWiFi()) return;
  for (const char *s : NTP_SERVERS) {
    int64_t u = askNtp(s);
    if (u > 1700000000LL) {
      unixAtSync = u; millisAtSync = millis(); timeOk = true;
      Serial.print("ntp: "); Serial.print(s); Serial.print(" unix "); Serial.println((long)u);
      provisionTls(u);
      return;
    }
  }
  Serial.println("ntp: no answer");
}

void fetchSolar() {
  lastSolarTry = millis();
  solarTried = true;
  if (!tlsReady) { solarError = "HTTPS not ready (Wi-Fi fw " + wifiFirmware + ")"; Serial.println(solarError); return; }
  if (!connectWiFi()) { solarError = "Wi-Fi not connected"; return; }
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(SOLAR_URL, CA_STARFIELD_G2)) { solarError = "cannot open connection"; return; }
  int code = http.GET();
  if (code != 200) { solarError = "hamqsl: HTTP " + String(code); Serial.println(solarError); http.end(); return; }
  String xml = http.getString();
  http.end();
  SolarData d = parseSolarXml(xml.c_str());
  if (!d.ok) { solarError = "unexpected XML (" + String(xml.length()) + " bytes)"; Serial.println(solarError); return; }
  solar = d; solarOk = true; millisSolar = millis(); solarError = "";
  Serial.print("hamqsl: SFI "); Serial.print(d.sfi); Serial.print(" A "); Serial.print(d.a);
  Serial.print(" K "); Serial.print(d.k); Serial.print(" updated "); Serial.println(d.updated);
}

int64_t nowUtc() { return unixAtSync + (int64_t)((millis() - millisAtSync) / 1000); }

// ---- drawing ----
void header() {
  tft.fillRect(0, 0, 320, 22, TFT_NAVY);
  tft.setTextFont(2); tft.setTextDatum(ML_DATUM); tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.drawString(CALLSIGN, 6, 11);
  int x = 92;
  for (int i = 0; i < 3; i++) {
    int w = tft.textWidth(PAGE_NAMES[i]) + 10;
    if (i == page) tft.fillRoundRect(x, 2, w, 18, 3, TFT_WHITE);
    tft.setTextColor(i == page ? TFT_NAVY : TFT_LIGHTGREY, i == page ? TFT_WHITE : TFT_NAVY);
    tft.drawString(PAGE_NAMES[i], x + 5, 11);
    x += w + 4;
  }
}

void footer(const String &s, uint16_t color) {
  tft.fillRect(0, 222, 320, 18, TFT_BLACK);
  tft.setTextFont(1); tft.setTextDatum(MC_DATUM); tft.setTextColor(color, TFT_BLACK);
  tft.drawString(s, 160, 231);
}

String ago(unsigned long m) {
  unsigned long min = (millis() - m) / 60000;
  return min == 0 ? String("just now") : String(min) + " min ago";
}

void pageStation(bool full) {
  if (!timeOk) {
    if (full) { tft.setTextFont(4); tft.setTextDatum(MC_DATUM); tft.setTextColor(TFT_YELLOW, TFT_BLACK);
                tft.drawString(timeTried ? "No time yet" : "Getting the time...", 160, 120); }
    return;
  }
  int64_t u = nowUtc();
  LocalTime t = toLocal(u, TZ_STANDARD_OFFSET_MIN, TZ_EU_SUMMER_TIME);
  if (!full && t.second == shownSecond) return;
  shownSecond = t.second;
  char b[48];
  snprintf(b, sizeof b, "%02d:%02d:%02d", t.hour, t.minute, t.second);
  digits.fillSprite(TFT_BLACK);
  digits.setTextFont(7); digits.setTextColor(TFT_GREEN, TFT_BLACK); digits.setTextDatum(MC_DATUM);
  digits.drawString(b, 150, 26);
  digits.pushSprite(10, 34);

  LocalTime z = toLocal(u, 0, false);
  snprintf(b, sizeof b, "  UTC  %02d:%02d:%02d  ", z.hour, z.minute, z.second);
  tft.setTextFont(4); tft.setTextDatum(MC_DATUM); tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawString(b, 160, 110);
  snprintf(b, sizeof b, "  %s %d %s %d  ", DAYS[t.weekday], t.day, MONTHS[t.month - 1], t.year);
  tft.setTextFont(2); tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(b, 160, 145);

  if (full || t.second == 0) {
    tft.setTextFont(4); tft.setTextColor(TFT_ORANGE, TFT_BLACK);
    tft.drawString(String(CALLSIGN) + "   " + LOCATOR, 160, 182);
    footer(String(t.summer ? "summer time" : "standard time") + "  -  NTP " + ago(millisAtSync),
           WiFi.status() == WL_CONNECTED ? TFT_DARKGREY : TFT_ORANGE);
  }
}

uint16_t conditionColor(Condition c) {
  return c == GOOD ? TFT_GREEN : c == FAIR ? TFT_YELLOW : c == POOR ? TFT_RED : TFT_DARKGREY;
}
const char *conditionText(Condition c) { return c == GOOD ? "good" : c == FAIR ? "fair" : c == POOR ? "poor" : "?"; }

void pageSolar() {
  if (!solarOk) {
    tft.setTextFont(4); tft.setTextDatum(MC_DATUM); tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString(solarTried ? "No solar data" : "Downloading...", 160, 100);
    if (solarError.length()) footer(solarError, TFT_RED);
    return;
  }
  struct { const char *n; String v; uint16_t c; } idx[4] = {
    {"SFI", String(solar.sfi), solar.sfi >= 120 ? TFT_GREEN : solar.sfi >= 90 ? TFT_YELLOW : TFT_ORANGE},
    {"SSN", String(solar.sunspots), TFT_WHITE},
    {"A", String(solar.a), solar.a <= 10 ? TFT_GREEN : solar.a <= 30 ? TFT_YELLOW : TFT_RED},
    {"K", String(solar.k), solar.k <= 2 ? TFT_GREEN : solar.k <= 4 ? TFT_YELLOW : TFT_RED}};
  tft.setTextDatum(TL_DATUM);
  for (int i = 0; i < 4; i++) {
    int x = 8 + i * 78;
    tft.setTextFont(2); tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK); tft.drawString(idx[i].n, x, 28);
    tft.setTextFont(4); tft.setTextColor(idx[i].c, TFT_BLACK); tft.drawString(idx[i].v, x, 44);
  }
  tft.setTextFont(2); tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString("band", 8, 76); tft.drawString("day", 140, 76); tft.drawString("night", 236, 76);
  for (int i = 0; i < 4; i++) {
    int y = 94 + i * 19;
    tft.setTextColor(TFT_WHITE, TFT_BLACK); tft.drawString(HF_BANDS[i], 8, y);
    tft.fillRoundRect(116, y, 80, 16, 3, conditionColor(solar.day[i]));
    tft.fillRoundRect(216, y, 80, 16, 3, conditionColor(solar.night[i]));
    tft.setTextColor(TFT_BLACK); tft.setTextDatum(TC_DATUM);
    tft.drawString(conditionText(solar.day[i]), 156, y);
    tft.drawString(conditionText(solar.night[i]), 256, y);
    tft.setTextDatum(TL_DATUM);
  }
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  String es = String("Es Europe  6m: ") + solar.esEurope6m + "  2m: " + solar.esEurope2m;
  es.replace("Band Closed", "closed");
  tft.drawString(es, 8, 174);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString(String("geomag ") + solar.geomag + "   noise " + solar.noise + "   X-ray " + solar.xray, 8, 194);
  footer(String("N0NBH ") + solar.updated + "  -  fetched " + ago(millisSolar),
         solarError.length() ? TFT_ORANGE : TFT_DARKGREY);
}

static const int CHANNEL_ROWS = 8;
static const int COL_N = 6, COL_NAME = 28, COL_RX = 92, COL_TX = 170, COL_TONE = 250;
void pageChannels() {
  tft.setTextFont(2); tft.setTextDatum(TL_DATUM); tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  // font 2 is proportional: every column at a fixed x
  tft.drawString("n", COL_N, 26); tft.drawString("name", COL_NAME, 26); tft.drawString("receive", COL_RX, 26);
  tft.drawString("transmit", COL_TX, 26); tft.drawString("tone", COL_TONE, 26);
  for (int r = 0; r < CHANNEL_ROWS; r++) {
    int i = firstChannel + r, y = 44 + r * 17;
    tft.fillRect(0, y, 320, 17, TFT_BLACK);
    if (i >= CHANNEL_COUNT) continue;
    const Channel &c = CHANNELS[i];
    uint16_t bg = i == selected ? TFT_DARKGREEN : TFT_BLACK;
    if (i == selected) tft.fillRect(0, y, 320, 17, bg);
    char tone[8];
    if (c.tone10) snprintf(tone, sizeof tone, "%d.%d", c.tone10 / 10, c.tone10 % 10); else snprintf(tone, sizeof tone, "-");
    char rx[12], tx[12];
    snprintf(rx, sizeof rx, "%ld.%04ld", c.rxHz / 1000000, c.rxHz % 1000000 / 100);
    snprintf(tx, sizeof tx, "%ld.%04ld", c.txHz / 1000000, c.txHz % 1000000 / 100);
    tft.setTextColor(!strcmp(c.confidence, "low") ? TFT_ORANGE : TFT_WHITE, bg);
    tft.drawString(String(c.n), COL_N, y + 1); tft.drawString(c.name, COL_NAME, y + 1);
    tft.drawString(rx, COL_RX, y + 1); tft.drawString(tx, COL_TX, y + 1); tft.drawString(tone, COL_TONE, y + 1);
  }
  tft.fillRect(0, 182, 320, 40, TFT_BLACK);
  const Channel &c = CHANNELS[selected];
  String d = String(c.where) + " (" + c.confidence + ")";
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  int cut = d.length();
  while (cut > 0 && tft.textWidth(d.substring(0, cut)) > 308) cut = d.lastIndexOf(' ', cut - 1);
  if (cut <= 0) cut = d.length();
  tft.drawString(d.substring(0, cut), 6, 184);
  if (cut < (int)d.length()) tft.drawString(d.substring(cut + 1), 6, 201);
  footer("joystick up/down to scroll  -  " + String(selected + 1) + "/" + String(CHANNEL_COUNT), TFT_DARKGREY);
}

void draw() {
  if (redraw) { tft.fillScreen(TFT_BLACK); header(); }
  bool full = redraw;
  redraw = false;
  if (page == 0) pageStation(full);
  else if (full && page == 1) pageSolar();
  else if (full && page == 2) pageChannels();
}

void goTo(int p) { page = (p + 3) % 3; redraw = true; shownSecond = -1; }

bool pressed(int pin) {  // with a little debounce
  static unsigned long last = 0;
  if (digitalRead(pin) == LOW && millis() - last > 250) { last = millis(); return true; }
  return false;
}

void setup() {
  Serial.begin(115200);
  for (int pin : {WIO_KEY_A, WIO_KEY_B, WIO_KEY_C, WIO_5S_UP, WIO_5S_DOWN, WIO_5S_LEFT, WIO_5S_RIGHT, WIO_5S_PRESS})
    pinMode(pin, INPUT_PULLUP);
  tft.begin(); tft.setRotation(3); tft.fillScreen(TFT_BLACK);
  digits.createSprite(300, 52);
  draw();
  syncTime();
  redraw = true; draw();
  fetchSolar();
}

void loop() {
  if (pressed(WIO_KEY_C)) goTo(0);
  else if (pressed(WIO_KEY_B)) goTo(1);
  else if (pressed(WIO_KEY_A)) goTo(2);
  else if (pressed(WIO_5S_RIGHT)) goTo(page + 1);
  else if (pressed(WIO_5S_LEFT)) goTo(page - 1);
  else if (page == 2 && pressed(WIO_5S_DOWN) && selected < CHANNEL_COUNT - 1) {
    selected++;
    if (selected >= firstChannel + CHANNEL_ROWS) firstChannel++;
    pageChannels();
  } else if (page == 2 && pressed(WIO_5S_UP) && selected > 0) {
    selected--;
    if (selected < firstChannel) firstChannel--;
    pageChannels();
  } else if (pressed(WIO_5S_PRESS)) {
    footer("refreshing...", TFT_YELLOW);
    if (page == 1) fetchSolar(); else syncTime();
    redraw = true;
  }
  if (millis() - lastTimeTry > (timeOk ? EVERY_30_MIN : RETRY)) { syncTime(); if (page == 0) redraw = true; }
  if (millis() - lastSolarTry > (solarOk && !solarError.length() ? EVERY_30_MIN : RETRY)) {
    fetchSolar(); if (page == 1) redraw = true;
  }
  draw();
  delay(20);
}
