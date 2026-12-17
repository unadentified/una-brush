/**
 ******************************************************************************
 * @file    Streak.hpp
 * @brief   Local calendar days and the consecutive-day streak.
 *
 * The kernel clock gives epoch seconds. Local dates are derived from an
 * INJECTED offset rather than from localtime(), so the arithmetic is testable
 * without a timezone database and does not depend on the machine the tests run
 * on. Civil dates come from days-since-epoch by integer arithmetic only: no
 * floating point, no <ctime>.
 *
 * This header includes only the C++ standard library.
 ******************************************************************************
 */

#ifndef BRUSH_STREAK_HPP
#define BRUSH_STREAK_HPP

#include <cstddef>
#include <cstdint>

#include "Session.hpp"

namespace brush
{

/// Days since 1970-01-01 in the local frame. 0 for instants before the epoch.
uint32_t localDayIndex(uint64_t epochSec, int32_t offsetMinutes);

/// "YYYY-MM-DD" (10 ASCII bytes plus the terminator). Writes "" when cap cannot
/// hold the whole date, so a short buffer can never yield half a date.
void formatDay(uint32_t day, char* out, std::size_t cap);

/**
 * @brief Days since 1970-01-01 for a civil date: the inverse of formatDay.
 *
 * Negative before the epoch, which is why it returns a signed count. This is how
 * the service turns the std::tm the kernel hands it into a day index - the same
 * arithmetic formatDay runs backwards, kept here rather than duplicated, so the
 * two cannot drift apart. month is 1..12 and day 1..31; an impossible date is
 * the caller's to reject, not this function's to guess at.
 */
int64_t civilDayIndex(int32_t year, uint32_t month, uint32_t day);

struct DayCount
{
    uint32_t day;
    uint16_t count;
};

struct StreakView
{
    uint16_t current   = 0;      ///< consecutive days with >= 1 session, ending on today
    bool     todayFull = false;  ///< today's count >= 2
    uint8_t  dayCount  = 0;      ///< <= 14
    DayCount days[14];           ///< chronological, oldest first, so days[dayCount-1].day == today
};

/**
 * @brief The streak as of todayDay, over a dense grid of at most 14 days.
 *
 * `offsetMinutes` is the trailing optional parameter rather than a fourth
 * required one because the record carries UTC epoch seconds and a day cannot be
 * derived from them without a local frame: a session at 23:30 local is the next
 * day's in UTC. Every call form that omits it means UTC.
 *
 * The grid always ends at today and is dense: a day with no session appears
 * with count == 0, so a gap is visible. Days before the epoch, and days after
 * today, are not emitted.
 */
StreakView computeStreak(const SessionRecord* r, uint16_t n, uint32_t todayDay,
                         uint8_t days = 14, int32_t offsetMinutes = 0);

}  // namespace brush

#endif  // BRUSH_STREAK_HPP
