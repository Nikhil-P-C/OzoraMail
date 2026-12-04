#include "core/Time.h"
#include <SDL3/SDL.h>
#include <cstdio>

namespace om::time {

static Epoch g_override = 0;

Epoch now() {
    if (g_override) return g_override;
    SDL_Time t = 0; SDL_GetCurrentTime(&t);
    return (Epoch)(t / 1000000000LL);
}
void setNowOverride(Epoch e) { g_override = e; }

DateTime local(Epoch e) {
    SDL_DateTime dt{};
    SDL_TimeToDateTime((SDL_Time)e * 1000000000LL, &dt, true);
    return DateTime{dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second, dt.day_of_week};
}

// SDL_DateTimeToTime reads the fields as UTC and needs a valid calendar date, so normalise month/day overflow first,
// then correct by the local-zone offset that applies at that moment.
Epoch fromLocal(int y, int m, int d, int hh, int mm, int ss) {
    y += (m - 1) / 12; m = (m - 1) % 12; if (m < 0) { m += 12; --y; } m += 1;
    int dayShift = 0;
    while (d < 1) { --m; if (m < 1) { m = 12; --y; } d += daysInMonth(y, m); }
    while (d > daysInMonth(y, m)) { d -= daysInMonth(y, m); ++m; if (m > 12) { m = 1; ++y; } }
    (void)dayShift;
    SDL_DateTime dt{}; dt.year = y; dt.month = m; dt.day = d; dt.hour = 12; dt.minute = 0; dt.second = 0;
    SDL_Time t = 0;
    if (!SDL_DateTimeToTime(&dt, &t)) return 0;
    Epoch base = (Epoch)(t / 1000000000LL);             // 12:00 "UTC" of the wanted day
    DateTime l = local(base);                           // what the local clock says at that instant
    SDL_DateTime ld{}; ld.year = l.y; ld.month = l.m; ld.day = l.d; ld.hour = l.hh; ld.minute = l.mm; ld.second = l.ss;
    SDL_Time lt = 0; SDL_DateTimeToTime(&ld, &lt);
    Epoch offset = (Epoch)(lt / 1000000000LL) - base;   // local - UTC
    return base - offset + (Epoch)(hh - 12) * 3600 + (Epoch)mm * 60 + ss;
}
int daysInMonth(int y, int m) {
    static const int dm[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
    return dm[(m - 1 + 12) % 12];
}
int weekdayOf(int y, int m, int d) {
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y -= 1;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}
Epoch startOfDay(Epoch e) { DateTime l = local(e); return fromLocal(l.y, l.m, l.d, 0, 0, 0); }
Epoch addDays(Epoch e, int days) { DateTime l = local(e); return fromLocal(l.y, l.m, l.d + days, l.hh, l.mm, l.ss); }
bool sameDay(Epoch a, Epoch b) { DateTime x = local(a), y = local(b); return x.y == y.y && x.m == y.m && x.d == y.d; }

const char* monthName(int m, bool s) {
    static const char* L[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    static const char* S[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    m = ((m - 1) % 12 + 12) % 12; return s ? S[m] : L[m];
}
const char* weekdayName(int w, bool s) {
    static const char* L[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char* S[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    w = ((w % 7) + 7) % 7; return s ? S[w] : L[w];
}

std::string clock12(Epoch e) {
    DateTime l = local(e); int h = l.hh % 12; if (h == 0) h = 12;
    char b[32]; std::snprintf(b, sizeof b, "%d:%02d %s", h, l.mm, l.hh < 12 ? "AM" : "PM"); return b;
}
std::string listTime(Epoch e, Epoch n) {
    DateTime l = local(e), c = local(n);
    if (sameDay(e, n)) return clock12(e);
    char b[40];
    if (l.y == c.y) std::snprintf(b, sizeof b, "%s %d", monthName(l.m, true), l.d);
    else std::snprintf(b, sizeof b, "%d/%d/%02d", l.m, l.d, l.y % 100);
    return b;
}
std::string fullDate(Epoch e) {
    DateTime l = local(e); char b[96];
    std::snprintf(b, sizeof b, "%s, %s %d, %d, %s", weekdayName(l.wday, true), monthName(l.m, true), l.d, l.y, clock12(e).c_str()); return b;
}
std::string quoteHeader(Epoch e) {
    DateTime l = local(e); char b[96];
    std::snprintf(b, sizeof b, "%s, %s %d, %d at %s", weekdayName(l.wday, true), monthName(l.m, true), l.d, l.y, clock12(e).c_str()); return b;
}
std::string messageDate(Epoch e, Epoch n) {
    Epoch diff = n - e;
    if (sameDay(e, n)) {
        std::string t = clock12(e); char b[96];
        if (diff < 60) return t + " (just now)";
        if (diff < 3600) { std::snprintf(b, sizeof b, "%s (%d minutes ago)", t.c_str(), (int)(diff / 60)); return b; }
        int h = (int)(diff / 3600); std::snprintf(b, sizeof b, "%s (%d hour%s ago)", t.c_str(), h, h == 1 ? "" : "s"); return b;
    }
    DateTime l = local(e), c = local(n); char b[64];
    if (l.y == c.y) std::snprintf(b, sizeof b, "%s %d", monthName(l.m, true), l.d);
    else std::snprintf(b, sizeof b, "%s %d, %d", monthName(l.m, true), l.d, l.y);
    return b;
}
std::string snoozeLabel(Epoch e, Epoch n) {
    DateTime l = local(e); char b[96];
    if (sameDay(e, n)) return "Today, " + clock12(e);
    if (sameDay(e, addDays(n, 1))) return "Tomorrow, " + clock12(e);
    std::snprintf(b, sizeof b, "%s, %s %d, %s", weekdayName(l.wday, true), monthName(l.m, true), l.d, clock12(e).c_str()); return b;
}
std::string shortSize(int64_t by) {
    char b[32];
    if (by < 1024) std::snprintf(b, sizeof b, "%lld B", (long long)by);
    else if (by < 1024 * 1024) std::snprintf(b, sizeof b, "%.0f KB", by / 1024.0);
    else if (by < 1024LL * 1024 * 1024) std::snprintf(b, sizeof b, "%.1f MB", by / 1048576.0);
    else std::snprintf(b, sizeof b, "%.1f GB", by / 1073741824.0);
    return b;
}

} // namespace om::tm
