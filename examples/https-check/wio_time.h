// wio_time.h — calendar math with no Arduino dependency, so it is unit-tested on a PC (tests/test_time.cpp).
// Unix time (seconds since 1970-01-01 UTC) -> local date and time with a fixed standard offset and, optionally,
// the European Union summer-time rule (last Sunday of March / October at 01:00 UTC).
#pragma once
#include <stdint.h>

struct LocalTime {
  int year, month, day;      // month 1-12
  int hour, minute, second;
  int weekday;               // 0 = Sunday
  bool summer;               // true when the EU summer-time offset (+1 h) applies
};

// Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm).
inline int64_t daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const int64_t yoe = y - era * 400;
  const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

inline void civilFromDays(int64_t z, int &y, int &m, int &d) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const int64_t doe = z - era * 146097;
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y = (int)(yoe + era * 400 + (m <= 2));
}

inline int64_t floorDiv(int64_t a, int64_t b) { return a >= 0 ? a / b : (a - b + 1) / b; }

// Last Sunday of a month, in days since 1970.
inline int64_t lastSunday(int year, int month) {
  int ny = month == 12 ? year + 1 : year, nm = month == 12 ? 1 : month + 1;
  int64_t last = daysFromCivil(ny, nm, 1) - 1;
  int dow = (int)(((last + 4) % 7 + 7) % 7);  // 1970-01-01 was a Thursday (4)
  return last - dow;
}

// EU rule: summer time from the last Sunday of March 01:00 UTC to the last Sunday of October 01:00 UTC.
inline bool euSummerTime(int64_t unixUtc) {
  int y, m, d;
  civilFromDays(floorDiv(unixUtc, 86400), y, m, d);
  int64_t start = lastSunday(y, 3) * 86400 + 3600;
  int64_t end = lastSunday(y, 10) * 86400 + 3600;
  return unixUtc >= start && unixUtc < end;
}

// standardOffsetMin: e.g. 60 for Central European Time, 0 for UTC/UK, 120 for Eastern European Time.
inline LocalTime toLocal(int64_t unixUtc, int standardOffsetMin, bool useEuDst) {
  LocalTime t;
  t.summer = useEuDst && euSummerTime(unixUtc);
  int64_t s = unixUtc + (int64_t)standardOffsetMin * 60 + (t.summer ? 3600 : 0);
  int64_t days = floorDiv(s, 86400);
  int64_t sec = s - days * 86400;
  civilFromDays(days, t.year, t.month, t.day);
  t.hour = (int)(sec / 3600);
  t.minute = (int)(sec % 3600 / 60);
  t.second = (int)(sec % 60);
  t.weekday = (int)(((days + 4) % 7 + 7) % 7);
  return t;
}

// NTP seconds (since 1900) -> Unix. The NTP field is 32-bit and wraps on 2036-02-07 (era 1).
inline int64_t unixFromNtp(uint32_t ntp) {
  const int64_t DIFF = 2208988800LL;
  int64_t s = (int64_t)ntp;
  if (s < DIFF) s += 4294967296LL;
  return s - DIFF;
}
