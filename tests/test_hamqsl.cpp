// Unit tests of hamqsl.h on a PC: the real hamqsl XML saved on 2026-11-26, plus deliberately broken copies.
#include "hamqsl.h"
#include <fstream>
#include <sstream>
#include <string>

static int errors = 0;
#define CHECK(cond, name) do { bool _ok = (cond); printf("%s %s\n", _ok ? "ok " : "ERR", name); if (!_ok) errors++; } while (0)

static std::string readFile(const char *f) {
  std::ifstream in(f); std::stringstream s; s << in.rdbuf(); return s.str();
}
static std::string replaceOnce(std::string s, const std::string &a, const std::string &b) {
  size_t i = s.find(a); if (i != std::string::npos) s.replace(i, a.size(), b); return s;
}

int main() {
  std::string xml = readFile("data/solarxml-2026-11-26.xml");
  CHECK(!xml.empty(), "test file read");

  // Values read by eye in the file (grep): SFI 87, sunspots 33, A 9, K 0, Good/Fair/Poor/Poor day and night.
  SolarData p = parseSolarXml(xml.c_str());
  CHECK(p.ok, "real XML: ok");
  CHECK(p.sfi == 87, "solar flux 87");
  CHECK(p.sunspots == 33, "sunspots 33");
  CHECK(p.a == 9, "A index 9 (leading space)");
  CHECK(p.k == 0, "K index 0, not <kindexnt>");
  CHECK(!strcmp(p.updated, "26 Nov 2026 2250 GMT"), "updated, trimmed");
  CHECK(!strcmp(p.xray, "B1.8"), "X-ray B1.8");
  CHECK(!strcmp(p.geomag, "INACTIVE"), "geomagnetic field");
  CHECK(!strcmp(p.noise, "S0-S1"), "noise S0-S1");
  CHECK(p.day[0] == GOOD && p.day[1] == FAIR && p.day[2] == POOR && p.day[3] == POOR, "day bands");
  CHECK(p.night[0] == GOOD && p.night[1] == FAIR && p.night[2] == POOR && p.night[3] == POOR, "night bands");
  CHECK(!strcmp(p.esEurope2m, "Band Closed"), "Es Europe 2 m");
  CHECK(!strcmp(p.esEurope6m, "Band Closed"), "Es Europe 6 m, not 2 m");

  // Deliberately broken
  SolarData q = parseSolarXml(replaceOnce(xml, "<solarflux>87</solarflux>", "<solarflux>NoRpt</solarflux>").c_str());
  CHECK(!q.ok, "flux NoRpt: not ok");
  q = parseSolarXml(xml.substr(0, xml.size() / 2).c_str());
  CHECK(!q.ok, "XML cut in half: not ok");
  q = parseSolarXml("");
  CHECK(!q.ok, "empty answer: not ok");
  q = parseSolarXml(replaceOnce(xml, "<band name=\"17m-15m\" time=\"night\">Poor", "<band name=\"17m-15m\" time=\"night\">Good").c_str());
  CHECK(q.night[2] == GOOD && q.day[2] == POOR, "one band changed: only that one changes");
  q = parseSolarXml(replaceOnce(xml, "location=\"europe_6m\">Band Closed", "location=\"europe_6m\">50MHz ES").c_str());
  CHECK(!strcmp(q.esEurope6m, "50MHz ES") && !strcmp(q.esEurope2m, "Band Closed"), "Es 6 m open, 2 m closed");

  {
    // <kindexnt> before <kindex>: the parser must not take the first tag starting with "kindex"
    std::string swapped = replaceOnce(xml, "<kindexnt>No Report</kindexnt>", "");
    swapped = replaceOnce(swapped, "<solarflux>", "<kindexnt>7</kindexnt>\n\t\t<solarflux>");
    SolarData r = parseSolarXml(swapped.c_str());
    CHECK(r.ok && r.k == 0, "<kindexnt> before <kindex>: K stays 0");
  }

  printf(errors ? "\n%d FAILED\n" : "\nall ok\n", errors);
  return errors ? 1 : 0;
}
