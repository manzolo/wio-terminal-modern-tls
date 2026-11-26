// hamqsl.h — parses the hamqsl.com (N0NBH) solar XML without libraries, so it is unit-tested on a PC
// (tests/test_hamqsl.cpp). Source: https://www.hamqsl.com/solarxml.php — please credit N0NBH when you show it.
#pragma once
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

// hamqsl HF band groups, in display order.
static const char *const HF_BANDS[4] = {"80m-40m", "30m-20m", "17m-15m", "12m-10m"};
enum Condition { UNKNOWN = -1, GOOD = 0, FAIR = 1, POOR = 2 };

struct SolarData {
  bool ok;                  // all main fields found
  int sfi, sunspots;        // solar flux index, sunspot number
  int a, k;                 // geomagnetic indices
  char xray[8];             // e.g. "B1.8"
  char geomag[20];          // geomagfield, e.g. "INACTIVE"
  char noise[12];           // signalnoise, e.g. "S0-S1"
  char updated[28];         // e.g. "26 Nov 2026 2249 GMT"
  Condition day[4], night[4];
  char esEurope2m[20], esEurope6m[20], esEurope4m[20];  // "Band Closed" or a status
};

// Copies the text between <tag ...> and </tag> (searching from `from`) into out, trimmed.
// Returns a pointer past the closing tag, or NULL.
inline const char *tagText(const char *from, const char *tag, char *out, size_t n) {
  char open[40], close[40];
  snprintf(open, sizeof open, "<%s", tag);
  snprintf(close, sizeof close, "</%s>", tag);
  const char *p = from;
  for (;;) {
    p = strstr(p, open);
    if (!p) return NULL;
    char c = p[strlen(open)];
    if (c == '>' || c == ' ') break;  // do not mistake <kindexnt> for <kindex>
    p += strlen(open);
  }
  p = strchr(p, '>');
  if (!p) return NULL;
  p++;
  const char *f = strstr(p, close);
  if (!f) return NULL;
  while (p < f && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
  const char *e = f;
  while (e > p && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) e--;
  size_t len = (size_t)(e - p);
  if (len >= n) len = n - 1;
  memcpy(out, p, len);
  out[len] = 0;
  return f + strlen(close);
}

inline bool tagInt(const char *xml, const char *tag, int &v) {
  char buf[16];
  if (!tagText(xml, tag, buf, sizeof buf)) return false;
  char *end;
  long x = strtol(buf, &end, 10);
  if (end == buf) return false;  // "NoRpt" or empty
  v = (int)x;
  return true;
}

inline Condition conditionFrom(const char *s) {
  if (!strcmp(s, "Good")) return GOOD;
  if (!strcmp(s, "Fair")) return FAIR;
  if (!strcmp(s, "Poor")) return POOR;
  return UNKNOWN;
}

// Finds <TAG name="NAME" ATTR="VAL">text</TAG> and copies the text.
inline bool elementWithAttrs(const char *xml, const char *tag, const char *name, const char *attr, const char *val,
                             char *out, size_t n) {
  char key1[48], key2[48], open[24];
  snprintf(key1, sizeof key1, "name=\"%s\"", name);
  snprintf(key2, sizeof key2, "%s=\"%s\"", attr, val);
  snprintf(open, sizeof open, "<%s ", tag);
  const char *p = xml;
  while ((p = strstr(p, open)) != NULL) {
    const char *gt = strchr(p, '>');
    if (!gt) return false;
    const char *k1 = strstr(p, key1), *k2 = strstr(p, key2);  // both keys must be inside this opening tag
    if (k1 && k2 && k1 < gt && k2 < gt) return tagText(p, tag, out, n) != NULL;
    p = gt;
  }
  return false;
}

inline SolarData parseSolarXml(const char *xml) {
  SolarData d;
  memset(&d, 0, sizeof d);
  for (int i = 0; i < 4; i++) d.day[i] = d.night[i] = UNKNOWN;
  bool all = true;
  all &= tagInt(xml, "solarflux", d.sfi);
  all &= tagInt(xml, "sunspots", d.sunspots);
  all &= tagInt(xml, "aindex", d.a);
  all &= tagInt(xml, "kindex", d.k);
  all &= tagText(xml, "updated", d.updated, sizeof d.updated) != NULL;
  tagText(xml, "xray", d.xray, sizeof d.xray);
  tagText(xml, "geomagfield", d.geomag, sizeof d.geomag);
  tagText(xml, "signalnoise", d.noise, sizeof d.noise);
  char buf[16];
  for (int i = 0; i < 4; i++) {
    if (elementWithAttrs(xml, "band", HF_BANDS[i], "time", "day", buf, sizeof buf)) d.day[i] = conditionFrom(buf);
    if (elementWithAttrs(xml, "band", HF_BANDS[i], "time", "night", buf, sizeof buf)) d.night[i] = conditionFrom(buf);
    all &= d.day[i] != UNKNOWN && d.night[i] != UNKNOWN;
  }
  elementWithAttrs(xml, "phenomenon", "E-Skip", "location", "europe", d.esEurope2m, sizeof d.esEurope2m);
  elementWithAttrs(xml, "phenomenon", "E-Skip", "location", "europe_6m", d.esEurope6m, sizeof d.esEurope6m);
  elementWithAttrs(xml, "phenomenon", "E-Skip", "location", "europe_4m", d.esEurope4m, sizeof d.esEurope4m);
  d.ok = all;
  return d;
}
