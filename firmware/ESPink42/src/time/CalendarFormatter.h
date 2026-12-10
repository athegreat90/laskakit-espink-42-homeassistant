#pragma once

#include <stdint.h>
#include <stddef.h>

enum class DisplayLanguage : uint8_t {
    English = 0,
    Spanish = 1
};

struct CivilDateTime {
    int32_t year;      // e.g. 2026
    uint8_t month;     // 1..12
    uint8_t day;       // 1..31
    uint8_t hour;      // 0..23
    uint8_t minute;    // 0..59
    uint8_t second;    // 0..59
    uint8_t weekday;   // 0=Sunday .. 6=Saturday
    bool isDst;
};

struct FormattedClockDate {
    char clockMain[12];   // "10:15", "12:00", "9:05", "00:05"
    char clockAmPm[4];    // "AM", "PM", or "" in 24h mode
    char weekday[24];     // "THURSDAY" / "MIÉRCOLES"
    char fullDate[36];    // "10 DECEMBER 2026" / "29 SEPTIEMBRE 2026"
    bool valid;
};

namespace CalendarFormatter {

bool isLeapYear(int32_t year);
uint8_t daysInMonth(int32_t year, uint8_t month);
CivilDateTime utcEpochToCivil(int64_t utcEpochSec);
int64_t civilToUtcEpoch(int32_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second);

/**
 * Converts UTC epoch seconds into local CivilDateTime using a POSIX TZ string
 * (e.g. "CET-1CEST,M3.5.0,M10.5.0/3" for Europe/Madrid).
 */
CivilDateTime utcToLocal(int64_t utcEpochSec, const char* posixTz);

DisplayLanguage parseLanguage(const char* langCode);
const char* weekdayName(uint8_t weekday, DisplayLanguage lang);
const char* monthName(uint8_t month, DisplayLanguage lang);

/**
 * Returns true when utcEpochSec falls inside local [startHour, endHour) (0..23).
 * Returns false if !timeValid or hours >= 24. Supports overnight wrap (startHour > endHour)
 * and all-day mode (startHour == endHour).
 */
bool isWithinLocalHourWindow(int64_t utcEpochSec,
                             const char* posixTz,
                             bool timeValid,
                             uint8_t startHour,
                             uint8_t endHour);

void formatClockTime(const CivilDateTime& dt, bool format12h, char* mainOut, size_t mainCap, char* amPmOut, size_t amPmCap);
FormattedClockDate formatDashboardDateTime(int64_t utcEpochSec, const char* posixTz, bool format12h, DisplayLanguage lang, bool timeValid);
void formatIso8601Utc(int64_t utcEpochSec, char* out, size_t outCap);

}  // namespace CalendarFormatter
