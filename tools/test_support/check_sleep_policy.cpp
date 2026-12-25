#include "sleep_policy.h"
#include <cassert>
#include <cstdio>

int main() {
    SleepSchedule s;
    // 2024-01-02 00:00 UTC. Supply laptop-local minutes independently of host TZ.
    constexpr int64_t day = 1704153600LL;
    auto at = [&](int hour, int minute) { return day + (hour * 60 + minute - 420) * 60; };
    assert(!inSleepWindow(s, at(23, 0))); // disabled by default
    s.enabled = true;
    assert(!inSleepWindow(s, at(21, 59)));
    assert(inSleepWindow(s, at(22, 0)));
    assert(inSleepWindow(s, at(0, 0)));
    assert(inSleepWindow(s, at(5, 59)));
    assert(!inSleepWindow(s, at(6, 0)));
    assert(!inSleepWindow(s, 0)); // unsynchronized time
    assert(!maySleep(s, at(23, 0), false, true, 120000, 60000));
    assert(!maySleep(s, at(23, 0), true, false, 120000, 60000));
    assert(!maySleep(s, at(23, 0), true, true, 119999, 60000));
    assert(maySleep(s, at(23, 0), true, true, 120000, 60000));
    assert(!maySleep(s, at(23, 0), true, true, 120000, 119000)); // new activity resets quiet interval
    assert(!maySleep(s, at(6, 0), true, true, 120000, 60000));
    // millis rollover after a long active session must not suppress sleep.
    assert(maySleep(s, at(23, 0), true, true, 29999u, UINT32_MAX - 30000u));
    s.start_min = 8 * 60; s.end_min = 10 * 60;
    assert(!inSleepWindow(s, at(7, 59)));
    assert(inSleepWindow(s, at(8, 0)));
    assert(!inSleepWindow(s, at(10, 0)));
    s.utc_offset_min = -300;
    assert(inSleepWindow(s, day + 13 * 3600)); // 08:00 UTC-5
    s.end_min = s.start_min;
    assert(!validSchedule(s));
    s.end_min = 600; s.quiet_s = 29;
    assert(!validSchedule(s));
    puts("PASS: sleep policy boundaries, overnight/local time, quiet reset, invalid clock, activity veto and millis rollover");
}
