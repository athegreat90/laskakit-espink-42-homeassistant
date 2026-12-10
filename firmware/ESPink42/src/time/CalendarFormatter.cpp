#include "CalendarFormatter.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

namespace CalendarFormatter {

namespace {

struct DstRule {
    uint8_t month = 0;   // 1..12
    uint8_t week = 0;    // 1..5 (5 = last)
    uint8_t wday = 0;    // 0=Sun..6=Sat
    int32_t timeSec = 7200;
    bool valid = false;
};

struct ParsedPosixTz {
    int32_t stdOffsetWestSec = 0;  // POSIX sign: CET-1 -> -3600 (west of UTC) -> local = utc - stdOffsetWestSec
    int32_t dstOffsetWestSec = 0;
    bool hasDst = false;
    DstRule start;
    DstRule end;
};

int32_t parseOffsetSeconds(const char*& p) {
    int sign = 1;
    if (*p == '+') {
        ++p;
    } else if (*p == '-') {
        sign = -1;
        ++p;
    }
    int h = 0, m = 0, s = 0;
    while (isdigit(static_cast<unsigned char>(*p))) {
        h = h * 10 + (*p - '0');
        ++p;
    }
    if (*p == ':') {
        ++p;
        while (isdigit(static_cast<unsigned char>(*p))) {
            m = m * 10 + (*p - '0');
            ++p;
        }
        if (*p == ':') {
            ++p;
            while (isdigit(static_cast<unsigned char>(*p))) {
                s = s * 10 + (*p - '0');
                ++p;
            }
        }
    }
    return sign * (h * 3600 + m * 60 + s);
}

int parseInt(const char*& p) {
    int val = 0;
    while (isdigit(static_cast<unsigned char>(*p))) {
        val = val * 10 + (*p - '0');
        ++p;
    }
    return val;
}

DstRule parseDstRule(const char*& p) {
    DstRule r;
    if (*p != 'M' && *p != 'm') {
        return r;
    }
    ++p;
    r.month = static_cast<uint8_t>(parseInt(p));
    if (*p != '.') return r;
    ++p;
    r.week = static_cast<uint8_t>(parseInt(p));
    if (*p != '.') return r;
    ++p;
    r.wday = static_cast<uint8_t>(parseInt(p));
    if (*p == '/') {
        ++p;
        r.timeSec = parseOffsetSeconds(p);
    } else {
        r.timeSec = 2 * 3600;
    }
    r.valid = (r.month >= 1 && r.month <= 12 && r.week >= 1 && r.week <= 5 && r.wday <= 6);
    return r;
}

ParsedPosixTz parsePosixTz(const char* tz) {
    ParsedPosixTz out;
    if (tz == nullptr || tz[0] == '\0') {
        return out;
    }
    const char* p = tz;
    while (*p != '\0' && isalpha(static_cast<unsigned char>(*p))) ++p;
    if (*p == '+' || *p == '-' || isdigit(static_cast<unsigned char>(*p))) {
        out.stdOffsetWestSec = parseOffsetSeconds(p);
    }
    if (*p == '\0') {
        return out;
    }
    while (*p != '\0' && isalpha(static_cast<unsigned char>(*p))) ++p;
    out.dstOffsetWestSec = out.stdOffsetWestSec - 3600;
    if (*p == '+' || *p == '-' || isdigit(static_cast<unsigned char>(*p))) {
        out.dstOffsetWestSec = parseOffsetSeconds(p);
    }
    if (*p == ',') {
        ++p;
        out.start = parseDstRule(p);
        if (*p == ',') {
            ++p;
            out.end = parseDstRule(p);
            out.hasDst = out.start.valid && out.end.valid;
        }
    }
    return out;
}

int64_t ruleTransitionUtc(int32_t year, const DstRule& rule, int32_t offsetWestBeforeTransition) {
    const uint8_t dim = daysInMonth(year, rule.month);
    const CivilDateTime firstOfMonth = utcEpochToCivil(civilToUtcEpoch(year, rule.month, 1, 0, 0, 0));
    const int delta = (static_cast<int>(rule.wday) - static_cast<int>(firstOfMonth.weekday) + 7) % 7;
    int day = 1 + delta + (static_cast<int>(rule.week) - 1) * 7;
    while (day > static_cast<int>(dim)) {
        day -= 7;
    }
    const int64_t localMidnightUtc = civilToUtcEpoch(year, rule.month, static_cast<uint8_t>(day), 0, 0, 0) + offsetWestBeforeTransition;
    return localMidnightUtc + rule.timeSec;
}

const char* const kWeekdaysEn[7] = {
    "SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"
};

const char* const kWeekdaysEs[7] = {
    "DOMINGO", "LUNES", "MARTES", "MIÉRCOLES", "JUEVES", "VIERNES", "SÁBADO"
};

const char* const kMonthsEn[12] = {
    "JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE",
    "JULY", "AUGUST", "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER"
};

const char* const kMonthsEs[12] = {
    "ENERO", "FEBRERO", "MARZO", "ABRIL", "MAYO", "JUNIO",
    "JULIO", "AGOSTO", "SEPTIEMBRE", "OCTUBRE", "NOVIEMBRE", "DICIEMBRE"
};

}  // namespace

bool isLeapYear(int32_t year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

uint8_t daysInMonth(int32_t year, uint8_t month) {
    static constexpr uint8_t kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 30;
    if (month == 2 && isLeapYear(year)) return 29;
    return kDays[month - 1];
}

// Howard Hinnant's civil-from-days algorithm (exact proleptic Gregorian)
CivilDateTime utcEpochToCivil(int64_t utcEpochSec) {
    int64_t days = utcEpochSec / 86400;
    int64_t rem = utcEpochSec % 86400;
    if (rem < 0) {
        rem += 86400;
        --days;
    }

    const int64_t z = days + 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const uint64_t doe = static_cast<uint64_t>(z - era * 146097);
    const uint64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = static_cast<int64_t>(yoe) + era * 400;
    const uint64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const uint64_t mp = (5 * doy + 2) / 153;
    const uint64_t d = doy - (153 * mp + 2) / 5 + 1;
    const uint64_t m = mp + (mp < 10 ? 3 : static_cast<uint64_t>(-9));
    y += (m <= 2);

    // 1970-01-01 was Thursday (4)
    int64_t wd = (days + 4) % 7;
    if (wd < 0) wd += 7;

    CivilDateTime dt{};
    dt.year = static_cast<int32_t>(y);
    dt.month = static_cast<uint8_t>(m);
    dt.day = static_cast<uint8_t>(d);
    dt.hour = static_cast<uint8_t>(rem / 3600);
    dt.minute = static_cast<uint8_t>((rem % 3600) / 60);
    dt.second = static_cast<uint8_t>(rem % 60);
    dt.weekday = static_cast<uint8_t>(wd);
    dt.isDst = false;
    return dt;
}

int64_t civilToUtcEpoch(int32_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second) {
    int64_t y = year - (month <= 2 ? 1 : 0);
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const uint64_t yoe = static_cast<uint64_t>(y - era * 400);
    const uint64_t mAdj = static_cast<uint64_t>(month) + (month > 2 ? static_cast<uint64_t>(-3) : 9ULL);
    const uint64_t doy = (153 * mAdj + 2) / 5 + day - 1;
    const uint64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const int64_t days = era * 146097 + static_cast<int64_t>(doe) - 719468;
    return days * 86400 + static_cast<int64_t>(hour) * 3600 + static_cast<int64_t>(minute) * 60 + second;
}

CivilDateTime utcToLocal(int64_t utcEpochSec, const char* posixTz) {
    const ParsedPosixTz tz = parsePosixTz(posixTz);
    bool isDst = false;

    if (tz.hasDst) {
        const CivilDateTime approx = utcEpochToCivil(utcEpochSec - tz.stdOffsetWestSec);
        const int64_t dstStartUtc = ruleTransitionUtc(approx.year, tz.start, tz.stdOffsetWestSec);
        const int64_t dstEndUtc = ruleTransitionUtc(approx.year, tz.end, tz.dstOffsetWestSec);

        if (dstStartUtc < dstEndUtc) {
            isDst = (utcEpochSec >= dstStartUtc && utcEpochSec < dstEndUtc);
        } else {
            // Southern hemisphere
            isDst = (utcEpochSec >= dstStartUtc || utcEpochSec < dstEndUtc);
        }
    }

    const int32_t activeOffsetWest = isDst ? tz.dstOffsetWestSec : tz.stdOffsetWestSec;
    CivilDateTime local = utcEpochToCivil(utcEpochSec - activeOffsetWest);
    local.isDst = isDst;
    return local;
}

DisplayLanguage parseLanguage(const char* langCode) {
    if (langCode != nullptr && (langCode[0] == 'e' || langCode[0] == 'E') &&
        (langCode[1] == 's' || langCode[1] == 'S')) {
        return DisplayLanguage::Spanish;
    }
    return DisplayLanguage::English;
}

const char* weekdayName(uint8_t weekday, DisplayLanguage lang) {
    const uint8_t idx = (weekday < 7) ? weekday : 0;
    return (lang == DisplayLanguage::Spanish) ? kWeekdaysEs[idx] : kWeekdaysEn[idx];
}

const char* monthName(uint8_t month, DisplayLanguage lang) {
    const uint8_t idx = (month >= 1 && month <= 12) ? (month - 1) : 0;
    return (lang == DisplayLanguage::Spanish) ? kMonthsEs[idx] : kMonthsEn[idx];
}

void formatClockTime(const CivilDateTime& dt, bool format12h, char* mainOut, size_t mainCap, char* amPmOut, size_t amPmCap) {
    if (format12h) {
        const bool isPm = dt.hour >= 12;
        uint8_t h12 = dt.hour % 12;
        if (h12 == 0) h12 = 12;
        snprintf(mainOut, mainCap, "%u:%02u", static_cast<unsigned>(h12), static_cast<unsigned>(dt.minute));
        snprintf(amPmOut, amPmCap, "%s", isPm ? "PM" : "AM");
    } else {
        snprintf(mainOut, mainCap, "%02u:%02u", static_cast<unsigned>(dt.hour), static_cast<unsigned>(dt.minute));
        if (amPmCap > 0) amPmOut[0] = '\0';
    }
}

FormattedClockDate formatDashboardDateTime(int64_t utcEpochSec,
                                           const char* posixTz,
                                           bool format12h,
                                           DisplayLanguage lang,
                                           bool timeValid) {
    FormattedClockDate out{};
    out.valid = timeValid;
    if (!timeValid || utcEpochSec < 1700000000LL) {
        out.valid = false;
        snprintf(out.clockMain, sizeof(out.clockMain), "--:--");
        out.clockAmPm[0] = '\0';
        snprintf(out.weekday, sizeof(out.weekday), "%s",
                 lang == DisplayLanguage::Spanish ? "HORA SIN SINCRON." : "TIME UNSYNC");
        snprintf(out.fullDate, sizeof(out.fullDate), "%s",
                 lang == DisplayLanguage::Spanish ? "ESPERANDO NTP" : "WAITING FOR NTP");
        return out;
    }

    const CivilDateTime local = utcToLocal(utcEpochSec, posixTz);
    formatClockTime(local, format12h, out.clockMain, sizeof(out.clockMain), out.clockAmPm, sizeof(out.clockAmPm));
    snprintf(out.weekday, sizeof(out.weekday), "%s", weekdayName(local.weekday, lang));
    snprintf(out.fullDate, sizeof(out.fullDate), "%u %s %ld",
             static_cast<unsigned>(local.day),
             monthName(local.month, lang),
             static_cast<long>(local.year));
    return out;
}

void formatIso8601Utc(int64_t utcEpochSec, char* out, size_t outCap) {
    if (out == nullptr || outCap == 0) return;
    if (utcEpochSec <= 0) {
        out[0] = '\0';
        return;
    }
    const CivilDateTime dt = utcEpochToCivil(utcEpochSec);
    snprintf(out, outCap, "%04ld-%02u-%02uT%02u:%02u:%02uZ",
             static_cast<long>(dt.year),
             static_cast<unsigned>(dt.month),
             static_cast<unsigned>(dt.day),
             static_cast<unsigned>(dt.hour),
             static_cast<unsigned>(dt.minute),
             static_cast<unsigned>(dt.second));
}

bool isWithinLocalHourWindow(int64_t utcEpochSec,
                             const char* posixTz,
                             bool timeValid,
                             uint8_t startHour,
                             uint8_t endHour) {
    if (!timeValid || startHour >= 24U || endHour >= 24U) {
        return false;
    }
    if (startHour == endHour) {
        return true;
    }
    const CivilDateTime local = utcToLocal(utcEpochSec, posixTz);
    if (startHour < endHour) {
        return (local.hour >= startHour && local.hour < endHour);
    }
    return (local.hour >= startHour || local.hour < endHour);
}

}  // namespace CalendarFormatter
