/**
 ******************************************************************************
 * @file    faces_test.cpp
 * @brief   The Today/Week/Export view: the noon split, today's two ticks, the
 *          week mask's bit positions over a dense 14-day grid, the streak, the
 *          last-session time and age, and an injected offset moving a late UTC
 *          session into the next local day.
 *
 * Every instant is a fixed epoch second and every offset is injected. Nothing
 * here reads a clock, a timezone or a file.
 ******************************************************************************/

#include <cstdio>

#include "TestHarness.hpp"

#include "Faces.hpp"
#include "Session.hpp"

using brush::FacesView;
using brush::SessionRecord;
using brush::buildFacesView;
using brush::kLastDayAgeNone;
using brush::kTodayTickAny;
using brush::kTodayTickEvening;

namespace
{

constexpr uint64_t kDay   = 86400ull;
constexpr uint64_t kHour  = 3600ull;
constexpr uint64_t kJan31 = 1769860800ull;   // 2026-01-31 12:00Z, local day 20484
constexpr uint64_t kFeb01 = kJan31 + kDay;

/// One finished session at the given instant; the other fields do not affect
/// any figure on these faces.
SessionRecord at(uint64_t startedAt)
{
    SessionRecord r;
    r.startedAt     = startedAt;
    r.elapsedSec    = 120u;
    r.quadrantsDone = 4u;
    r.endedEarly    = false;
    return r;
}

/// The given hour and minute on the day `daysBack` before kJan31, in UTC.
uint64_t dayAt(uint64_t daysBack, int64_t hour, int64_t minute)
{
    const int64_t base   = static_cast<int64_t>(kJan31);
    const int64_t day    = base - static_cast<int64_t>(daysBack) * 86400;
    const int64_t offset = hour * 3600 + minute * 60 - 12 * 3600;

    return static_cast<uint64_t>(day + offset);
}

/// Bit for slot i (0 = 13 days ago .. 13 = today), morning or evening.
uint32_t bit(uint32_t i, bool evening)
{
    return 1u << (2u * i + (evening ? 1u : 0u));
}

}  // namespace

TEST(faces, the_morning_evening_split_is_noon_local)
{
    // 11:59 local is MORNING: today's "any" tick, and the morning bit today.
    SessionRecord morning[1];
    morning[0] = at(kJan31 - 60ull);   // 11:59Z on the same day
    const FacesView m = buildFacesView(morning, 1u, kJan31, 0);
    EXPECT_EQ(m.todayTicks, kTodayTickAny);
    EXPECT_EQ(m.weekMask, bit(13u, false));
    EXPECT_EQ(m.lastHour, 11);
    EXPECT_EQ(m.lastMinute, 59);

    // 12:00 local is EVENING: both ticks, and the evening bit.
    SessionRecord noon[1];
    noon[0] = at(kJan31);
    const FacesView n = buildFacesView(noon, 1u, kJan31, 0);
    EXPECT_EQ(n.todayTicks, kTodayTickAny | kTodayTickEvening);
    EXPECT_EQ(n.weekMask, bit(13u, true));
    EXPECT_EQ(n.lastHour, 12);
    EXPECT_EQ(n.lastMinute, 0);
}

TEST(faces, a_two_session_day_sets_both_ticks)
{
    // Newest first, as the store hands them over: the evening one is recs[0].
    SessionRecord r[2];
    r[0] = at(kJan31);          // 12:00 today, evening
    r[1] = at(kJan31 - 3ull * kHour);   // 09:00 today, morning

    const FacesView v = buildFacesView(r, 2u, kJan31 + 11ull * kHour, 0);
    EXPECT_EQ(v.todayTicks, kTodayTickAny | kTodayTickEvening);
    EXPECT_EQ(v.streak, 1);   // one day, not two: a day counts once
    EXPECT_EQ(v.weekMask, bit(13u, false) | bit(13u, true));
}

TEST(faces, the_week_mask_is_positioned_from_thirteen_days_ago)
{
    // Newest first. One morning thirteen days back, one evening seven days back,
    // one evening three days back, one morning today, nothing in between - and
    // one session fourteen days back, which is outside the grid and must not
    // appear at all.
    SessionRecord r[5];
    r[0] = at(dayAt(0u, 9u, 0u));    // today, morning    -> i = 13
    r[1] = at(dayAt(3u, 21u, 30u));  // 3 days ago, evening -> i = 10
    r[2] = at(dayAt(7u, 7u, 10u));   // 7 days ago, morning -> i = 6
    r[3] = at(dayAt(13u, 8u, 0u));   // 13 days ago, morning -> i = 0
    r[4] = at(dayAt(14u, 8u, 0u));   // 14 days ago: outside the grid

    const FacesView v = buildFacesView(r, 5u, kJan31, 0);

    const uint32_t expected = bit(0u, false) | bit(6u, false) | bit(10u, true) | bit(13u, false);
    EXPECT_EQ(v.weekMask, expected);

    // Yesterday is a hole: both of its bits are clear, and so is the day before
    // the 13-day-old session. A gap must not shift the rows.
    EXPECT_EQ(v.weekMask & (bit(12u, false) | bit(12u, true) | bit(11u, true)), 0u);

    // 28 bits is the whole mask: nothing outside the grid can have been set.
    EXPECT_EQ(v.weekMask >> 28, 0u);
}

TEST(faces, the_streak_is_the_days_in_a_row_ending_today)
{
    SessionRecord r[3];
    r[0] = at(kJan31);                 // today
    r[1] = at(kJan31 - kDay);          // yesterday
    r[2] = at(kJan31 - 2ull * kDay);   // the day before

    const FacesView three = buildFacesView(r, 3u, kJan31 + 10ull * kHour, 0);
    EXPECT_EQ(three.streak, 3);
    EXPECT_EQ(three.weekMask, bit(13u, true) | bit(12u, true) | bit(11u, true));

    // A day with no session yet keeps yesterday's run: the number is what the wearer
    // earned, not a zero until they brush.
    const FacesView lagging = buildFacesView(r + 1, 2u, kJan31 + 10ull * kHour, 0);
    EXPECT_EQ(lagging.streak, 2);
    EXPECT_EQ(lagging.todayTicks, 0);
}

TEST(faces, the_last_session_time_and_age)
{
    // Today's newest session at 21:40 local.
    SessionRecord today[2];
    today[0] = at(dayAt(0u, 21u, 40u));
    today[1] = at(dayAt(0u, 7u, 0u));
    const FacesView t = buildFacesView(today, 2u, kJan31 + 23ull * kHour / 2ull, 0);
    EXPECT_EQ(t.lastHour, 21);
    EXPECT_EQ(t.lastMinute, 40);
    EXPECT_EQ(t.lastDayAge, 0);

    // Only yesterday has a session: age 1, and the streak still stands at 1 because
    // today is allowed to be empty without ending the run.
    SessionRecord yesterday[1];
    yesterday[0] = at(dayAt(1u, 20u, 5u));
    const FacesView y = buildFacesView(yesterday, 1u, kJan31, 0);
    EXPECT_EQ(y.lastHour, 20);
    EXPECT_EQ(y.lastMinute, 5);
    EXPECT_EQ(y.lastDayAge, 1);
    EXPECT_EQ(y.streak, 1);

    // Three days ago is not "recent": the face has no fourth state, so it reads
    // the same as no history at all.
    SessionRecord older[1];
    older[0] = at(dayAt(3u, 20u, 5u));
    const FacesView o = buildFacesView(older, 1u, kJan31, 0);
    EXPECT_EQ(o.lastDayAge, kLastDayAgeNone);
}

TEST(faces, an_offset_moves_a_late_utc_session_into_the_next_local_day)
{
    // The session is at 2026-01-31 23:30Z; "now" is 2026-02-01 00:30Z, so the
    // session is yesterday in UTC but today in a +120 frame.
    SessionRecord r[1];
    r[0] = at(kJan31 + 11ull * kHour + 30ull * 60ull);

    const uint64_t now = kFeb01 + 30ull * 60ull;

    const FacesView utc = buildFacesView(r, 1u, now, 0);
    EXPECT_EQ(utc.lastDayAge, 1);
    EXPECT_EQ(utc.todayTicks, 0);
    EXPECT_EQ(utc.streak, 1);   // yesterday's session, still standing
    EXPECT_EQ(utc.weekMask & bit(13u, false), 0u);   // not today in UTC

    const FacesView local = buildFacesView(r, 1u, now, 120);
    EXPECT_EQ(local.lastDayAge, 0);
    EXPECT_EQ(local.lastHour, 1);     // 01:30 local
    EXPECT_EQ(local.lastMinute, 30);
    EXPECT_EQ(local.todayTicks, kTodayTickAny);   // 01:30 is morning
    EXPECT_EQ(local.weekMask, bit(13u, false));
    EXPECT_EQ(local.streak, 1);
}

TEST(faces, an_empty_history_is_all_zero)
{
    const FacesView v = buildFacesView(nullptr, 0u, kJan31, 0);
    EXPECT_EQ(v.streak, 0);
    EXPECT_EQ(v.todayTicks, 0);
    EXPECT_EQ(v.weekMask, 0u);
    EXPECT_EQ(v.lastHour, 0);
    EXPECT_EQ(v.lastMinute, 0);
    EXPECT_EQ(v.lastDayAge, kLastDayAgeNone);

    // Same answer for an array nobody filled: the length is what matters.
    SessionRecord empty[1];
    const FacesView e = buildFacesView(empty, 0u, kJan31, -840);
    EXPECT_EQ(e.streak, 0);
    EXPECT_EQ(e.todayTicks, 0);
    EXPECT_EQ(e.weekMask, 0u);
    EXPECT_EQ(e.lastDayAge, kLastDayAgeNone);
}

TEST(faces, todays_evening_is_the_same_bit_in_the_row_and_in_the_grid)
{
    // P0. The Today face's two half-day ticks and the Week grid's last row are
    // two readings of one fact: slot kFacesDays-1 is today, bit 2i morning and
    // 2i+1 evening. A frame pair once showed "Evening done" beside a dark
    // evening dot - because the Week shot was taken before the session was
    // recorded, not because the numbers disagreed. This pins the agreement so
    // that only a real defect can produce that pair again.
    SessionRecord r[1];
    r[0] = at(dayAt(0, 20, 30));   // tonight, EVENING

    const FacesView v = buildFacesView(r, 1u, kJan31, 0);
    const uint32_t  last = brush::kFacesDays - 1u;

    EXPECT_EQ(v.todayTicks & kTodayTickEvening, kTodayTickEvening);
    EXPECT_EQ((v.weekMask >> (2u * last + 1u)) & 0x1u, 1u);   // today's evening
    EXPECT_EQ((v.weekMask >> (2u * last)) & 0x1u, 0u);        // today's morning
    EXPECT_EQ(v.streak, 1);

    // And the morning is the mirror image: same slot, the other bit, and the
    // any-tick while the evening stays dark.
    r[0] = at(dayAt(0, 7, 10));
    const FacesView m = buildFacesView(r, 1u, kJan31, 0);
    EXPECT_EQ(m.todayTicks, kTodayTickAny);
    EXPECT_EQ((m.weekMask >> (2u * last)) & 0x1u, 1u);
    EXPECT_EQ((m.weekMask >> (2u * last + 1u)) & 0x1u, 0u);
}

TEST(faces, a_zero_second_session_is_not_a_brush)
{
    // A session ended in its first second records elapsedSec 0. The faces and
    // the streak must ignore it: it never ticks today's half-day, never sets a
    // week-mask bit, and never extends the streak or claims to be the last
    // brush. An older build could still have written such a line to the store.
    SessionRecord r[2];
    r[0] = at(kJan31);                    // today, but zero seconds
    r[0].elapsedSec    = 0u;
    r[0].quadrantsDone = 0u;
    r[0].endedEarly    = true;
    r[1] = at(kJan31 - kDay);             // yesterday, a real 120 s brush

    const FacesView mixed = buildFacesView(r, 2u, kJan31, 0);
    EXPECT_EQ(mixed.todayTicks, 0);
    EXPECT_EQ(mixed.weekMask, bit(12u, true));
    EXPECT_EQ(mixed.streak, 1);           // yesterday's run only, not extended
    EXPECT_EQ(mixed.lastDayAge, 1);       // the zero-second line is not the last brush
    EXPECT_EQ(mixed.lastHour, 12);
    EXPECT_EQ(mixed.lastMinute, 0);

    // With the zero-second record alone, nothing has been brushed at all.
    const FacesView onlyZero = buildFacesView(r, 1u, kJan31, 0);
    EXPECT_EQ(onlyZero.todayTicks, 0);
    EXPECT_EQ(onlyZero.weekMask, 0u);
    EXPECT_EQ(onlyZero.streak, 0);
    EXPECT_EQ(onlyZero.lastDayAge, kLastDayAgeNone);
}

TEST(faces, a_future_session_is_not_drawn_as_today)
{
    // Clock skew: a session dated tomorrow must not fill today's bits. It is
    // outside the grid, so nothing appears for it.
    SessionRecord r[1];
    r[0] = at(kJan31 + kDay + kHour);

    const FacesView v = buildFacesView(r, 1u, kJan31, 0);
    EXPECT_EQ(v.weekMask, 0u);
    EXPECT_EQ(v.todayTicks, 0);
    EXPECT_EQ(v.streak, 0);
    EXPECT_EQ(v.lastDayAge, kLastDayAgeNone);
}
