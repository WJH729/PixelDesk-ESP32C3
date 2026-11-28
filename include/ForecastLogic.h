#pragma once
#include <stdint.h>
#include <stddef.h>

namespace ForecastLogic {
constexpr int DAYS = 3;
constexpr int SWITCH_HOUR = 22;
constexpr uint32_t TITLE_MS = 800;
struct Date { int year, month, day; };
constexpr bool leap(int year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }
constexpr int monthDays(int year, int month) {
  return month == 2 ? (leap(year) ? 29 : 28) :
    (month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31);
}
constexpr bool valid(Date d) {
  return d.year >= 1970 && d.year <= 9999 && d.month >= 1 && d.month <= 12 &&
    d.day >= 1 && d.day <= monthDays(d.year, d.month);
}
constexpr int key(Date d) { return valid(d) ? d.year * 10000 + d.month * 100 + d.day : 0; }
constexpr Date next(Date d) {
  return d.day < monthDays(d.year, d.month) ? Date{d.year, d.month, d.day + 1} :
    d.month < 12 ? Date{d.year, d.month + 1, 1} : Date{d.year + 1, 1, 1};
}
constexpr bool tomorrow(int hour, bool explicitTomorrow = false) { return explicitTomorrow || hour >= SWITCH_HOUR; }
constexpr int target(Date today, int hour, bool explicitTomorrow = false) {
  return valid(today) ? key(tomorrow(hour, explicitTomorrow) ? next(today) : today) : 0;
}
constexpr int parseDate(const char* text) {
  if (!text) return 0;
  int parts[3] = {}; int part = 0;
  for (int i = 0; i < 10; ++i) {
    if (!text[i]) return 0;
    if (i == 4 || i == 7) { if (text[i] != '-') return 0; ++part; continue; }
    if (text[i] < '0' || text[i] > '9') return 0;
    parts[part] = parts[part] * 10 + text[i] - '0';
  }
  if (text[10]) return 0;
  return key({parts[0], parts[1], parts[2]});
}
template <typename Day, size_t N>
constexpr int findIndex(const Day (&days)[N], int date) {
  if (!date) return -1;
  for (size_t i = 0; i < N; ++i) if (days[i].valid && days[i].date == date) return int(i);
  return -1;
}
static_assert(target({2026,10,17},21) == 20261017 && target({2026,10,17},22) == 20261018, "22:00 forecast switch");
static_assert(target({2026,10,17},0,true) == 20261018 && target({2026,10,18},0) == 20261018, "explicit tomorrow and midnight");
static_assert(key(next({2026,12,31})) == 20270101 && key(next({2028,2,28})) == 20280229 &&
              key(next({2100,2,28})) == 21000301 && !valid({2026,2,29}), "forecast calendar boundaries");
static_assert(parseDate("2028-02-29") == 20280229 && parseDate("2026-02-29") == 0 &&
              parseDate("") == 0 && parseDate("2026/10/17") == 0 && parseDate("2026-10-17x") == 0 &&
              parseDate(nullptr) == 0, "strict API forecast dates");
struct CheckDay { bool valid; int date; };
constexpr CheckDay CHECK_DAYS[] = {{true,20261017},{true,20261018},{true,20261019}};
static_assert(findIndex(CHECK_DAYS,target({2026,10,17},22)) == 1 &&
              findIndex(CHECK_DAYS,target({2026,10,18},0,true)) == 2 &&
              findIndex(CHECK_DAYS,20261020) == -1 && findIndex(CHECK_DAYS,0) == -1,
              "select by calendar date, including cached data across midnight");
}
