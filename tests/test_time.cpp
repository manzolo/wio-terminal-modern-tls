// Unit tests of wio_time.h on a PC. Expected values come from `TZ=Europe/Rome date -d @N` (CET/CEST, EU rule).
#include "wio_time.h"
#include <cstdio>

static int errors = 0;
static void check(const char *name, int64_t unix, int a, int m, int g, int hh, int mm, int ss, int dow, bool leg) {
  LocalTime d = toLocal(unix, 60, true);
  bool ok = d.year == a && d.month == m && d.day == g && d.hour == hh && d.minute == mm && d.second == ss &&
            d.weekday == dow && d.summer == leg;
  printf("%s %-40s %04d-%02d-%02d %02d:%02d:%02d dow=%d %s\n", ok ? "ok " : "ERR", name, d.year, d.month, d.day,
         d.hour, d.minute, d.second, d.weekday, d.summer ? "CEST" : "CET");
  if (!ok) errors++;
}

int main() {
  check("epoch", 0, 1970, 1, 1, 1, 0, 0, 4, false);
  check("2026-11-26 22:45 UTC (winter)", 1795733100, 2026, 11, 26, 23, 45, 0, 4, false);
  check("2026-07-15 10:00 UTC (summer)", 1784109600, 2026, 7, 15, 12, 0, 0, 3, true);
  check("2026-03-29 00:59:59 UTC, before the change", 1774745999, 2026, 3, 29, 1, 59, 59, 0, false);
  check("2026-03-29 01:00:00 UTC, summer time starts", 1774746000, 2026, 3, 29, 3, 0, 0, 0, true);
  check("2026-10-25 00:59:59 UTC, last summer second", 1792889999, 2026, 10, 25, 2, 59, 59, 0, true);
  check("2026-10-25 01:00:00 UTC, back to standard", 1792890000, 2026, 10, 25, 2, 0, 0, 0, false);
  check("2028-02-29 12:00 UTC (leap year)", 1835438400, 2028, 2, 29, 13, 0, 0, 2, false);
  check("2026-12-31 23:30 UTC, New Year in Rome", 1798759800, 2027, 1, 1, 0, 30, 0, 5, false);

  {
    LocalTime u = toLocal(1784109600, 0, false);  // 2026-07-15 10:00 UTC, no offset, no DST
    bool ok = u.hour == 10 && !u.summer;
    printf("%s UTC only: %02d:%02d\n", ok ? "ok " : "ERR", u.hour, u.minute);
    if (!ok) errors++;
  }

  // NTP: 2026-11-26 22:45 UTC = 1795733100 + 2208988800
  int64_t u = unixFromNtp((uint32_t)(1795733100LL + 2208988800LL));
  printf("%s NTP -> Unix: %lld\n", u == 1795733100 ? "ok " : "ERR", (long long)u);
  if (u != 1795733100) errors++;
  int64_t u2 = unixFromNtp(1000u);  // era 1: 2036-02-07 06:28:16 UTC + 1000 s
  printf("%s NTP era 1 (after 2036): %lld\n", u2 == 2085978496LL + 1000 ? "ok " : "ERR", (long long)u2);
  if (u2 != 2085978496LL + 1000) errors++;

  printf(errors ? "\n%d FAILED\n" : "\nall ok\n", errors);
  return errors ? 1 : 0;
}
