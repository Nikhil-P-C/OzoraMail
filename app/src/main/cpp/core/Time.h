// core/Time.h - clock (injectable for tests), calendar maths and the Gmail-style date formats.
#pragma once
#include <cstdint>
#include <string>

namespace om::time {

using Epoch = int64_t;   // seconds since 1970-01-01 UTC

struct DateTime { int y = 1970, m = 1, d = 1, hh = 0, mm = 0, ss = 0, wday = 4; };   // wday 0=Sunday

Epoch now();
void  setNowOverride(Epoch e);          // tests / screenshots; 0 = real clock
DateTime local(Epoch e);                // local time zone
Epoch fromLocal(int y, int m, int d, int hh = 0, int mm = 0, int ss = 0);   // d/m may overflow (normalised)
int   daysInMonth(int y, int m);
int   weekdayOf(int y, int m, int d);   // 0=Sunday
Epoch startOfDay(Epoch e);
Epoch addDays(Epoch e, int days);
bool  sameDay(Epoch a, Epoch b);

const char* monthName(int m, bool shortName);
const char* weekdayName(int w, bool shortName);

std::string clock12(Epoch e);                    // "10:42 AM"
std::string listTime(Epoch e, Epoch now);        // today "10:42 AM", this year "Dec 1", else "12/1/25"
std::string fullDate(Epoch e);                   // "Tue, Dec 1, 2026, 10:15 AM"
std::string messageDate(Epoch e, Epoch now);     // "Dec 1" / "10:42 AM (2 hours ago)"
std::string snoozeLabel(Epoch e, Epoch now);     // "Tomorrow, 8:00 AM"
std::string quoteHeader(Epoch e);                // "Tue, Dec 1, 2026 at 10:15 AM"
std::string shortSize(int64_t bytes);            // "1.2 MB"

} // namespace om::tm
