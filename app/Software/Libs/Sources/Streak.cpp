/**
 ******************************************************************************
 * @file    Streak.cpp
 * @brief   Local days and the streak - see Streak.hpp.
 *
 * The civil-date conversion is Howard Hinnant's days_from_civil inverse: pure
 * integer arithmetic, correct across month boundaries and leap years, valid for
 * any day count a uint32 can hold.
 ******************************************************************************
 */

#include "Streak.hpp"

namespace brush
{
namespace
{

constexpr int64_t  kSecondsPerDay  = 86400;
constexpr uint32_t kMaxGridDays    = 14u;
constexpr int64_t  kEpochShiftDays = 719468;   // days from 0000-03-01 to 1970-01-01

/// "YYYY-MM-DD" into tmp; returns the length (always 10 for years 0..9999).
std::size_t formatCivil(int64_t year, uint32_t month, uint32_t dom, char* tmp)
{
    std::size_t n = 0u;

    // At least four digits, and more if the year genuinely needs them. The grid
    // only ever holds recent days, so this is a guard rather than a case.
    char   digits[8];
    std::size_t d = 0u;
    int64_t y = (year < 0) ? -year : year;
    do
    {
        digits[d++] = static_cast<char>('0' + (y % 10));
        y /= 10;
    } while (y > 0 && d < sizeof digits);

    while (d < 4u)
    {
        digits[d++] = '0';
    }
    if (year < 0)
    {
        tmp[n++] = '-';
    }
    while (d > 0u)
    {
        tmp[n++] = digits[--d];
    }

    tmp[n++] = '-';
    tmp[n++] = static_cast<char>('0' + (month / 10u));
    tmp[n++] = static_cast<char>('0' + (month % 10u));
    tmp[n++] = '-';
    tmp[n++] = static_cast<char>('0' + (dom / 10u));
    tmp[n++] = static_cast<char>('0' + (dom % 10u));
    tmp[n]   = '\0';
    return n;
}

}  // namespace

int64_t civilDayIndex(int32_t year, uint32_t month, uint32_t day)
{
    // days_from_civil: the same era shift formatDay undoes, run the other way.
    const int64_t  y   = static_cast<int64_t>(year) - ((month <= 2u) ? 1 : 0);
    const int64_t  era = (y >= 0 ? y : y - 399) / 400;
    const uint32_t yoe = static_cast<uint32_t>(y - era * 400);                      // [0, 399]
    const uint32_t mp  = (month > 2u) ? (month - 3u) : (month + 9u);               // [0, 11]
    const uint32_t doy = (153u * mp + 2u) / 5u + day - 1u;                         // [0, 365]
    const uint32_t doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;                 // [0, 146096]

    return era * 146097 + static_cast<int64_t>(doe) - kEpochShiftDays;
}

uint32_t localDayIndex(uint64_t epochSec, int32_t offsetMinutes)
{
    // An instant before 1970 minus a negative offset would go below zero; the
    // grid starts at the epoch, so that is day 0 rather than a huge number.
    const int64_t base = (epochSec > static_cast<uint64_t>(INT64_MAX))
                             ? INT64_MAX
                             : static_cast<int64_t>(epochSec);
    const int64_t local = base + static_cast<int64_t>(offsetMinutes) * 60;

    if (local < 0)
    {
        return 0u;
    }
    return static_cast<uint32_t>(local / kSecondsPerDay);
}

void formatDay(uint32_t day, char* out, std::size_t cap)
{
    if (out == nullptr || cap == 0u)
    {
        return;
    }

    // civil_from_days: shift the era to start in March, so the leap day is the
    // last day of the year and the month arithmetic is linear.
    const int64_t z   = static_cast<int64_t>(day) + kEpochShiftDays;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const uint32_t doe = static_cast<uint32_t>(z - era * 146097);            // [0, 146096]
    const uint32_t yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;  // [0, 399]
    const int64_t  y   = static_cast<int64_t>(yoe) + era * 400;
    const uint32_t doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);         // [0, 365]
    const uint32_t mp  = (5u * doy + 2u) / 153u;                             // [0, 11]
    const uint32_t dom = doy - (153u * mp + 2u) / 5u + 1u;                   // [1, 31]
    const uint32_t mon = (mp < 10u) ? (mp + 3u) : (mp - 9u);                 // [1, 12]
    const int64_t  year = y + ((mon <= 2u) ? 1 : 0);

    char        tmp[24];
    const std::size_t n = formatCivil(year, mon, dom, tmp);

    if (n + 1u > cap)
    {
        out[0] = '\0';   // never half a date
        return;
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        out[i] = tmp[i];
    }
    out[n] = '\0';
}

StreakView computeStreak(const SessionRecord* r, uint16_t n, uint32_t todayDay,
                         uint8_t days, int32_t offsetMinutes)
{
    StreakView view;

    if (days == 0u)
    {
        days = 1u;
    }
    if (days > kMaxGridDays)
    {
        days = static_cast<uint8_t>(kMaxGridDays);
    }

    const uint32_t span  = static_cast<uint32_t>(days) - 1u;
    const uint32_t first = (todayDay > span) ? (todayDay - span) : 0u;

    // The grid: dense, chronological, ending on today.
    uint8_t count = 0u;
    for (uint32_t d = first; d <= todayDay; ++d)
    {
        view.days[count].day   = d;
        view.days[count].count = 0u;
        ++count;
        if (d == 0xFFFFFFFFu)
        {
            break;   // a uint32 wrap cannot happen for a real day, but not looping is cheap
        }
    }
    view.dayCount = count;

    for (uint16_t i = 0u; i < n && r != nullptr; ++i)
    {
        if (r[i].elapsedSec == 0u)
        {
            continue;   // a zero-second session is not a brush
        }
        const uint32_t day = localDayIndex(r[i].startedAt, offsetMinutes);
        if (day < first || day > todayDay)
        {
            continue;   // outside the window: before it, or in the future
        }
        DayCount& slot = view.days[day - first];
        if (slot.count < 0xFFFFu)
        {
            ++slot.count;
        }
    }

    view.todayFull = (view.dayCount > 0u) && (view.days[view.dayCount - 1u].count >= 2u);

    // Consecutive days with at least one session, counting back. A day with two
    // sessions does not extend it twice - it is one day.
    //
    // Today is allowed to be empty without ending the run: at 07:00 the streak is
    // yesterday's number, not zero. A wearer on a forty-day run who opens the app
    // before brushing must not be told they have nothing. The run ends at the first
    // *whole* day missed, which is the day before yesterday.
    int32_t start = static_cast<int32_t>(view.dayCount) - 1;
    if (start >= 0 && view.days[start].count == 0u)
    {
        --start;   // today not yet brushed
    }

    uint16_t current = 0u;
    for (int32_t i = start; i >= 0; --i)
    {
        if (view.days[i].count == 0u)
        {
            break;
        }
        ++current;
    }
    view.current = current;

    return view;
}

}  // namespace brush
