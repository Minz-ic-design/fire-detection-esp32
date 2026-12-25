#pragma once
#include <stdint.h>

struct SleepSchedule {
    bool enabled = false;
    int start_min = 1320, end_min = 360, utc_offset_min = 420;
    uint32_t quiet_s = 60;
};

inline bool validSchedule(const SleepSchedule &s) {
    return s.start_min >= 0 && s.start_min < 1440 && s.end_min >= 0 &&
           s.end_min < 1440 && s.start_min != s.end_min &&
           s.utc_offset_min >= -720 && s.utc_offset_min <= 840 &&
           s.quiet_s >= 30 && s.quiet_s <= 86400;
}

inline bool inSleepWindow(const SleepSchedule &s, int64_t epoch_s) {
    if (!s.enabled || !validSchedule(s) || epoch_s < 1704067200LL) return false;
    const int minute = (int)(((epoch_s / 60 + s.utc_offset_min) % 1440 + 1440) % 1440);
    return s.start_min < s.end_min ? minute >= s.start_min && minute < s.end_min
                                : minute >= s.start_min || minute < s.end_min;
}

inline bool maySleep(const SleepSchedule &s, int64_t epoch_s, bool clock_ok,
                     bool safe, uint32_t now_ms, uint32_t quiet_since_ms) {
    return clock_ok && safe && inSleepWindow(s, epoch_s) &&
           now_ms - quiet_since_ms >= s.quiet_s * 1000u;
}
