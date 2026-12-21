/**
 ******************************************************************************
 * @file    streak_test.cpp
 * @brief   Local calendar days and the consecutive-day streak: seven in a row,
 *          a gap that resets it, a month boundary, a full day, and a corrupt
 *          line read through the real store.
 *
 * Every date here is a fixed epoch second. Nothing reads the clock, nothing
 * reads the timezone, and nothing sleeps.
 ******************************************************************************
 */

#include <cstring>
#include <string>

#include "TestHarness.hpp"

#include "Session.hpp"
#include "Streak.hpp"

using brush::SessionFile;
using brush::SessionRecord;
using brush::SessionStore;
using brush::StreakView;
using brush::computeStreak;
using brush::formatDay;
using brush::localDayIndex;

namespace
{

// Fixed instants, all at 12:00 UTC unless a test says otherwise.
constexpr uint64_t kDaySec     = 86400ull;
constexpr uint64_t kJan25      = 1769342400ull;   // 2026-01-25 12:00Z
constexpr uint64_t kJan31      = 1769860800ull;   // 2026-01-31 12:00Z
constexpr uint64_t kFeb01      = 1769947200ull;   // 2026-02-01 12:00Z
constexpr uint32_t kJan31Day   = 20484u;
constexpr uint32_t kFeb01Day   = 20485u;

class MemFile : public SessionFile
{
public:
    std::string data;

    bool readAll(char* out, std::size_t cap, std::size_t& len) override
    {
        const std::size_t n = data.size() < cap ? data.size() : cap;
        if (n > 0u)
        {
            std::memcpy(out, data.data(), n);
        }
        len = n;
        return true;
    }

    bool writeAll(const char* in, std::size_t len) override
    {
        data.assign(in, len);
        return true;
    }
};

SessionRecord at(uint64_t startedAt, uint16_t elapsedSec = 120u, uint8_t quads = 4u)
{
    SessionRecord r;
    r.startedAt     = startedAt;
    r.elapsedSec    = elapsedSec;
    r.quadrantsDone = quads;
    r.endedEarly    = false;
    return r;
}

}  // namespace

TEST(streak, local_day_index_is_utc_when_no_offset_is_given)
{
    EXPECT_EQ(localDayIndex(kJan31, 0), kJan31Day);
    EXPECT_EQ(localDayIndex(kFeb01, 0), kFeb01Day);
}

TEST(streak, local_day_index_applies_the_injected_offset)
{
    // 2026-01-31 23:30Z. An hour east it is already February.
    const uint64_t lateEvening = kJan31 + 11ull * 3600ull + 30ull * 60ull;
    EXPECT_EQ(localDayIndex(lateEvening, 0), kJan31Day);
    EXPECT_EQ(localDayIndex(lateEvening, 60), kFeb01Day);

    // 2026-01-31 00:30Z. An hour west it is still the 30th.
    const uint64_t earlyMorning = kJan31 - 11ull * 3600ull - 30ull * 60ull;
    EXPECT_EQ(localDayIndex(earlyMorning, 0), kJan31Day);
    EXPECT_EQ(localDayIndex(earlyMorning, -60), 20483u);
}

TEST(streak, local_day_index_before_the_epoch_is_zero)
{
    EXPECT_EQ(localDayIndex(0ull, 0), 0u);
    EXPECT_EQ(localDayIndex(100ull, 0), 0u);
    EXPECT_EQ(localDayIndex(100ull, -120), 0u);   // would go below the epoch
}

TEST(streak, format_day_writes_iso_dates)
{
    char buf[16];
    formatDay(0u, buf, sizeof buf);
    EXPECT_STR_EQ(buf, "1970-01-01");

    formatDay(kJan31Day, buf, sizeof buf);
    EXPECT_STR_EQ(buf, "2026-01-31");

    formatDay(kFeb01Day, buf, sizeof buf);
    EXPECT_STR_EQ(buf, "2026-02-01");
}

TEST(streak, format_day_crosses_a_month_and_a_leap_day)
{
    char buf[16];

    formatDay(19781u, buf, sizeof buf);
    EXPECT_STR_EQ(buf, "2024-02-28");
    formatDay(19782u, buf, sizeof buf);
    EXPECT_STR_EQ(buf, "2024-02-29");   // the leap day exists
    formatDay(19783u, buf, sizeof buf);
    EXPECT_STR_EQ(buf, "2024-03-01");
}

TEST(streak, format_day_refuses_a_buffer_that_cannot_hold_a_date)
{
    char buf[8];
    formatDay(kJan31Day, buf, sizeof buf);
    EXPECT_STR_EQ(buf, "");   // never half a date
}

TEST(streak, seven_consecutive_days_is_seven)
{
    SessionRecord r[7];
    for (uint16_t i = 0u; i < 7u; ++i)
    {
        r[i] = at(kJan25 + static_cast<uint64_t>(i) * kDaySec);
    }

    const StreakView v = computeStreak(r, 7u, kJan31Day);
    EXPECT_EQ(v.current, 7);
    EXPECT_EQ(v.dayCount, 14);
    EXPECT_TRUE(!v.todayFull);   // one session a day
}

TEST(streak, a_missed_day_resets_the_streak)
{
    // 25, 26, then nothing on 27, then 28..31.
    SessionRecord r[6];
    r[0] = at(kJan25);
    r[1] = at(kJan25 + kDaySec);
    r[2] = at(kJan25 + 3ull * kDaySec);
    r[3] = at(kJan25 + 4ull * kDaySec);
    r[4] = at(kJan25 + 5ull * kDaySec);
    r[5] = at(kJan25 + 6ull * kDaySec);

    const StreakView v = computeStreak(r, 6u, kJan31Day);
    EXPECT_EQ(v.current, 4);   // 31, 30, 29, 28 - and 27 stops it
}

TEST(streak, the_streak_counts_across_a_month_boundary)
{
    SessionRecord r[2];
    r[0] = at(kJan31);
    r[1] = at(kFeb01);

    const StreakView v = computeStreak(r, 2u, kFeb01Day);
    EXPECT_EQ(v.current, 2);
    EXPECT_EQ(v.days[v.dayCount - 1u].day, kFeb01Day);
    EXPECT_EQ(v.days[v.dayCount - 2u].day, kJan31Day);
}

TEST(streak, a_day_with_two_sessions_is_full_and_counts_once)
{
    SessionRecord r[3];
    r[0] = at(kJan31 - 6ull * 3600ull);   // 06:00Z, morning
    r[1] = at(kJan31 + 6ull * 3600ull);   // 18:00Z, evening
    r[2] = at(kJan31 - kDaySec);          // yesterday

    const StreakView v = computeStreak(r, 3u, kJan31Day);
    EXPECT_TRUE(v.todayFull);
    EXPECT_EQ(v.current, 2);   // two days, not three
    EXPECT_EQ(v.days[v.dayCount - 1u].count, 2);
}

TEST(streak, today_with_no_session_keeps_the_run_standing)
{
    // The run ends at the first whole day missed, so an unbrushed today still shows
    // yesterday's number.
    SessionRecord r[2];
    r[0] = at(kJan31 - kDaySec);
    r[1] = at(kJan31 - 2ull * kDaySec);

    const StreakView v = computeStreak(r, 2u, kJan31Day);
    EXPECT_EQ(v.current, 2);
    EXPECT_TRUE(!v.todayFull);
}

TEST(streak, the_grid_is_dense_and_ends_on_today)
{
    // One session, today only. Every other slot must still be emitted, with 0.
    SessionRecord r[1];
    r[0] = at(kJan31);

    const StreakView v = computeStreak(r, 1u, kJan31Day);
    EXPECT_EQ(v.dayCount, 14);
    EXPECT_EQ(v.days[0].day, kJan31Day - 13u);
    EXPECT_EQ(v.days[13].day, kJan31Day);

    uint8_t zeros = 0u;
    for (uint8_t i = 0u; i < v.dayCount; ++i)
    {
        if (v.days[i].count == 0u)
        {
            ++zeros;
        }
    }
    EXPECT_EQ(zeros, 13);

    // Chronological, one day apart: no gap can hide.
    for (uint8_t i = 1u; i < v.dayCount; ++i)
    {
        EXPECT_EQ(v.days[i].day, v.days[i - 1u].day + 1u);
    }
}

TEST(streak, days_after_today_are_not_emitted)
{
    SessionRecord r[2];
    r[0] = at(kJan31);                    // today
    r[1] = at(kFeb01);                    // tomorrow

    const StreakView v = computeStreak(r, 2u, kJan31Day);
    EXPECT_EQ(v.days[v.dayCount - 1u].day, kJan31Day);
    EXPECT_EQ(v.days[v.dayCount - 1u].count, 1);
    EXPECT_EQ(v.current, 1);
}

TEST(streak, a_short_grid_starts_at_the_epoch)
{
    SessionRecord r[2];
    r[0] = at(2ull * kDaySec);
    r[1] = at(3ull * kDaySec);

    const StreakView v = computeStreak(r, 2u, 3u);
    EXPECT_EQ(v.dayCount, 4);   // days 0..3, not negative days
    EXPECT_EQ(v.days[0].day, 0u);
    EXPECT_EQ(v.current, 2);
}

TEST(streak, the_grid_honours_a_smaller_window)
{
    SessionRecord r[1];
    r[0] = at(kJan31);

    const StreakView v = computeStreak(r, 1u, kJan31Day, 7u);
    EXPECT_EQ(v.dayCount, 7);
    EXPECT_EQ(v.days[6].day, kJan31Day);
}

TEST(streak, a_corrupt_line_is_skipped_and_the_survivors_still_count)
{
    // Through the real store: a good line, a line cut in half, a good line.
    MemFile file;
    file.data =
        "{\"startedAt\":1769774400,\"elapsedSec\":120,\"quadrantsDone\":4,\"endedEarly\":false}\n"
        "{\"startedAt\":17698\n"
        "{\"startedAt\":1769860800,\"elapsedSec\":120,\"quadrantsDone\":4,\"endedEarly\":false}\n";

    SessionStore store(file);
    SessionRecord loaded[8];
    const uint16_t n = store.load(loaded, 8u);
    EXPECT_EQ(n, 2);

    const StreakView v = computeStreak(loaded, n, kJan31Day);
    EXPECT_EQ(v.current, 2);   // the 30th and the 31st survive
}

TEST(streak, a_session_at_midnight_local_lands_on_the_right_day)
{
    // 2026-01-31 23:30Z is 2026-02-01 00:30 at +60. With the offset supplied,
    // the session counts for the 1st, not the 31st.
    SessionRecord r[1];
    r[0] = at(kJan31 + 11ull * 3600ull + 30ull * 60ull);

    const StreakView utc = computeStreak(r, 1u, kJan31Day);
    EXPECT_EQ(utc.current, 1);

    const StreakView local = computeStreak(r, 1u, kFeb01Day, 14u, 60);
    EXPECT_EQ(local.current, 1);
    EXPECT_EQ(local.days[local.dayCount - 1u].count, 1);

    // And it is not also counted on the 31st.
    const StreakView localAsJan31 = computeStreak(r, 1u, kJan31Day, 14u, 60);
    EXPECT_EQ(localAsJan31.days[localAsJan31.dayCount - 1u].count, 0);
    EXPECT_EQ(localAsJan31.current, 0);
}

TEST(streak, a_zero_second_session_does_not_count_as_a_brushed_day)
{
    // elapsedSec 0 is a session ended before a whole second was brushed; it
    // must not fill a day in the grid or extend the run.
    SessionRecord r[2];
    r[0] = at(kJan31, 0u, 0u);            // today, 0 s
    r[1] = at(kJan31 - kDaySec);          // yesterday, a real brush

    const StreakView v = computeStreak(r, 2u, kJan31Day);
    EXPECT_EQ(v.days[v.dayCount - 1u].count, 0u);   // today is still empty
    EXPECT_EQ(v.current, 1);                         // only yesterday counts
    EXPECT_TRUE(!v.todayFull);

    // A zero-second line on its own leaves no day brushed.
    const StreakView z = computeStreak(r, 1u, kJan31Day);
    EXPECT_EQ(z.current, 0);
    EXPECT_EQ(z.days[z.dayCount - 1u].count, 0u);
}

TEST(streak, civil_day_index_inverts_format_day)
{
    // The service turns the kernel's std::tm into a day index with this, and a
    // real date must survive the round trip: leap day, month ends, year end.
    EXPECT_EQ(brush::civilDayIndex(1970, 1u, 1u), 0);
    EXPECT_EQ(brush::civilDayIndex(2026, 1u, 31u), static_cast<int64_t>(kJan31Day));
    EXPECT_EQ(brush::civilDayIndex(2024, 2u, 29u), static_cast<int64_t>(19782u));   // leap day
    EXPECT_EQ(brush::civilDayIndex(2025, 3u, 1u), static_cast<int64_t>(20148u));
    EXPECT_EQ(brush::civilDayIndex(1969, 12u, 31u), -1);   // before the epoch

    // Round trip: the day index formatDay prints is the one the index maps back.
    char text[16];
    brush::formatDay(static_cast<uint32_t>(kJan31Day), text, sizeof text);
    EXPECT_STR_EQ(text, "2026-01-31");
}
