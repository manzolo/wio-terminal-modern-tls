// config.h — your station. Edit and re-upload.
#pragma once

static const char *CALLSIGN = "N0CALL";   // your callsign
static const char *LOCATOR = "AA00aa";    // your Maidenhead locator

// Local time: standard offset from UTC in minutes, and whether the EU summer-time rule applies.
// Central Europe: 60, true. UK/Portugal: 0, true. Eastern Europe: 120, true. Elsewhere: your offset, false.
static const int TZ_STANDARD_OFFSET_MIN = 60;
static const bool TZ_EU_SUMMER_TIME = true;

static const char *NTP_SERVERS[] = {"pool.ntp.org", "time.google.com", "time.cloudflare.com"};
static const char *SOLAR_URL = "https://www.hamqsl.com/solarxml.php";
