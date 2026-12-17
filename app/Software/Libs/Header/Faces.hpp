/**
 ******************************************************************************
 * @file    Faces.hpp
 * @brief   Everything the Today, Week and Export faces draw, derived from the
 *          session list in one pass.
 *
 * One builder rather than three: the three faces are three views of the same
 * history, and computing them together means they can never disagree about
 * which day it is or which session was the last one. The service ships this
 * struct in the snapshot, so the GUI does no date arithmetic at all.
 *
 * MORNING is a local hour below 12, EVENING the rest of the day. The split is a
 * product rule, not a calendar one, and it is applied to the local clock - the
 * epoch second plus the injected offset - so a 23:30 UTC session at +120 is the
 * next local day's early-morning session, not today's evening one.
 *
 * Day indices and the streak come from Streak.hpp, which owns the civil-date
 * arithmetic and the "a day with no session yet makes the streak 0" rule.
 *
 * This header includes only the C++ standard library.
 ******************************************************************************/

#ifndef BRUSH_FACES_HPP
#define BRUSH_FACES_HPP

#include <cstdint>

#include "Session.hpp"

namespace brush
{

/// weekMask: 2 bits per day, morning then evening, over a dense 14-day grid.
constexpr uint8_t  kFacesDays        = 14;
constexpr uint8_t  kTodayTickAny     = 1u << 0;   ///< at least one session today
constexpr uint8_t  kTodayTickEvening = 1u << 1;   ///< at least one of them is EVENING
constexpr uint8_t  kLastDayAgeNone   = 255u;      ///< lastDayAge: no recent session
constexpr uint8_t  kMorningHourSplit = 12u;
constexpr int32_t  kMaxOffsetMinutes = 840;       ///< +-14 h: no real zone is wider

struct FacesView
{
    uint16_t streak      = 0;   ///< consecutive days ending today; 0 when today has none
    uint8_t  todayTicks  = 0;   ///< kTodayTickAny | kTodayTickEvening
    uint32_t weekMask    = 0;   ///< 28 bits, oldest first: bit (2i) morning, bit (2i+1) evening
    uint8_t  lastHour    = 0;   ///< local hour of the newest session; 0 when there is none
    uint8_t  lastMinute  = 0;   ///< local minute of the newest session; 0 when there is none
    uint8_t  lastDayAge  = 0;   ///< 0 today, 1 yesterday, kLastDayAgeNone otherwise
};

/**
 * @brief The four faces' data as of nowEpochSec.
 *
 * `newestFirst` is SessionStore::load's order (newest first); recs[0] is the
 * "last session" the Today face names. `offsetMinutes` is the local frame the
 * day boundaries and the morning/evening split are measured in.
 *
 * The week grid is dense and ends today, matching computeStreak: a day with no
 * session contributes two zero bits, so a gap is visible as a hole rather than
 * as a shifted row. Days before the grid - including a session 14 days old - do
 * not appear, and a session dated after today is ignored.
 *
 * `lastDayAge` is 255 both when there is no session at all and when the newest
 * one is older than yesterday: the face's copy only has three states ("today",
 * "yesterday", "not recent"), and a stale session must not read as recent. The
 * same 255 is what an invalid clock would leave behind, so the face needs no
 * fourth case.
 */
FacesView buildFacesView(const SessionRecord* newestFirst, uint16_t n,
                         uint64_t nowEpochSec, int32_t offsetMinutes);

}  // namespace brush

#endif  // BRUSH_FACES_HPP
