/**
 ******************************************************************************
 * @file    Faces.cpp
 * @brief   The Today/Week/Export view - see Faces.hpp for the rules.
 *
 * One pass over the session list fills every field. No heap, no clock, no
 * stdio: the only state is the view being built.
 ******************************************************************************/

#include "Faces.hpp"

#include "Streak.hpp"

namespace brush
{
namespace
{

/// Minute of the local day, 0..1439.
uint32_t localMinuteOfDay(uint64_t epochSec, int32_t offsetMinutes)
{
    // Clamped exactly as localDayIndex clamps it, so the hour and the day can
    // never come from two different instants.
    const int64_t base  = (epochSec > static_cast<uint64_t>(INT64_MAX))
                              ? INT64_MAX
                              : static_cast<int64_t>(epochSec);
    int64_t       local = base + static_cast<int64_t>(offsetMinutes) * 60;
    if (local < 0)
    {
        local = 0;
    }
    return static_cast<uint32_t>((local % 86400) / 60);
}

bool isMorning(uint32_t minuteOfDay)
{
    return (minuteOfDay / 60u) < kMorningHourSplit;
}

}  // namespace

FacesView buildFacesView(const SessionRecord* newestFirst, uint16_t n,
                         uint64_t nowEpochSec, int32_t offsetMinutes)
{
    FacesView view;

    if (offsetMinutes > kMaxOffsetMinutes)
    {
        offsetMinutes = kMaxOffsetMinutes;
    }
    if (offsetMinutes < -kMaxOffsetMinutes)
    {
        offsetMinutes = -kMaxOffsetMinutes;
    }

    const uint32_t today = localDayIndex(nowEpochSec, offsetMinutes);

    // The grid, oldest first, ending today. Capped at today near the epoch, the
    // same way computeStreak caps it, so bit i means the same day in both.
    const uint32_t span  = static_cast<uint32_t>(kFacesDays) - 1u;
    const uint32_t first = (today > span) ? (today - span) : 0u;

    for (uint16_t i = 0u; i < n && newestFirst != nullptr; ++i)
    {
        const SessionRecord& rec = newestFirst[i];
        if (rec.elapsedSec == 0u)
        {
            continue;   // a zero-second session is not a brush
        }
        const uint32_t day = localDayIndex(rec.startedAt, offsetMinutes);
        if (day < first || day > today)
        {
            continue;   // before the grid, or dated in the future
        }

        const bool evening = !isMorning(localMinuteOfDay(rec.startedAt, offsetMinutes));

        const uint32_t slot = day - first;
        view.weekMask |= 1u << (2u * slot + (evening ? 1u : 0u));

        if (day == today)
        {
            view.todayTicks |= kTodayTickAny;
            if (evening)
            {
                view.todayTicks |= kTodayTickEvening;
            }
        }
    }

    // The literal rule, unchanged: a day with no session yet leaves it at 0.
    view.streak = computeStreak(newestFirst, n, today, kFacesDays, offsetMinutes).current;

    // The newest record that is an actual brush: a zero-second line (written by
    // an older build before the guard) is not something the wearer brushed.
    uint16_t lastIdx = 0u;
    while (newestFirst != nullptr && lastIdx < n && newestFirst[lastIdx].elapsedSec == 0u)
    {
        ++lastIdx;
    }
    if (newestFirst == nullptr || lastIdx >= n)
    {
        view.lastDayAge = kLastDayAgeNone;
        return view;
    }

    const SessionRecord& last = newestFirst[lastIdx];
    const uint32_t       minuteOfDay = localMinuteOfDay(last.startedAt, offsetMinutes);
    view.lastHour   = static_cast<uint8_t>(minuteOfDay / 60u);
    view.lastMinute = static_cast<uint8_t>(minuteOfDay % 60u);

    const uint32_t lastDay = localDayIndex(last.startedAt, offsetMinutes);
    if (lastDay == today)
    {
        view.lastDayAge = 0u;
    }
    else if (today > 0u && lastDay == today - 1u)
    {
        view.lastDayAge = 1u;
    }
    else
    {
        view.lastDayAge = kLastDayAgeNone;
    }

    return view;
}

}  // namespace brush
