/**
 ******************************************************************************
 * @file    timer_test.cpp
 * @brief   The brushing timer's state machine: quadrant boundaries, the pause
 *          arithmetic, early end, backwards-clock clamping, and the names.
 *
 * Every instant is injected; nothing here sleeps or reads a clock.
 ******************************************************************************
 */

#include "TestHarness.hpp"

#include "BrushTimer.hpp"
#include "Session.hpp"

using brush::BrushTimer;
using brush::TimerState;
using brush::kQuadrantMs;
using brush::kSessionMs;

TEST(timer, starts_idle)
{
    BrushTimer t;
    EXPECT_EQ(t.state(), TimerState::Idle);
    EXPECT_TRUE(!t.isDone());
    EXPECT_TRUE(!t.endedEarly());
    EXPECT_EQ(t.elapsedMs(), 0u);
    EXPECT_EQ(t.remainingMs(), kSessionMs);
    EXPECT_EQ(t.quadrantIndex(), 0);
    EXPECT_EQ(t.quadrantsDone(), 0);
}

TEST(timer, start_runs_from_zero)
{
    BrushTimer t;
    t.start(1000, 0);
    EXPECT_EQ(t.state(), TimerState::Running);
    EXPECT_EQ(t.elapsedMs(), 0u);
    EXPECT_EQ(t.remainingMs(), kSessionMs);
}

TEST(timer, start_is_a_no_op_when_already_running)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    t.tick(10000);
    t.start(50000, 0);   // must not restart the session under the wearer
    EXPECT_EQ(t.state(), TimerState::Running);
    EXPECT_EQ(t.elapsedMs(), 10000u);
}

TEST(timer, quadrant_index_at_every_boundary)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count

    t.tick(29999);
    EXPECT_EQ(t.quadrantIndex(), 0);

    // Inclusive: at exactly 30 s the wearer has moved on to quadrant 1.
    t.tick(30000);
    EXPECT_EQ(t.quadrantIndex(), 1);

    t.tick(59999);
    EXPECT_EQ(t.quadrantIndex(), 1);
    t.tick(60000);
    EXPECT_EQ(t.quadrantIndex(), 2);

    t.tick(90000);
    EXPECT_EQ(t.quadrantIndex(), 3);

    // 119 s is still the fourth quadrant, and still not Done.
    t.tick(119000);
    EXPECT_EQ(t.quadrantIndex(), 3);
    EXPECT_TRUE(!t.isDone());
}

TEST(timer, done_only_at_the_full_two_minutes)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count

    t.tick(119999);
    EXPECT_EQ(t.state(), TimerState::Running);
    EXPECT_TRUE(!t.isDone());

    t.tick(120000);
    EXPECT_EQ(t.state(), TimerState::Done);
    EXPECT_TRUE(t.isDone());
    EXPECT_EQ(t.quadrantIndex(), 3);
    EXPECT_EQ(t.elapsedMs(), kSessionMs);
    EXPECT_EQ(t.remainingMs(), 0u);
    EXPECT_EQ(t.quadrantsDone(), 4);
    EXPECT_TRUE(!t.endedEarly());
}

TEST(timer, pause_excludes_the_paused_stretch)
{
    // start(0), tick(45000), pause(45000), resume(200000), tick(230000)
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    t.tick(45000);
    t.pause(45000);
    EXPECT_EQ(t.state(), TimerState::Paused);
    EXPECT_EQ(t.elapsedMs(), 45000u);

    // The 155 s spent paused is not brushing time: right after resume the count
    // is still 45 s.
    t.resume(200000);
    EXPECT_EQ(t.state(), TimerState::Running);
    EXPECT_EQ(t.elapsedMs(), 45000u);

    t.tick(230000);
    EXPECT_EQ(t.elapsedMs(), 75000u);
}

TEST(timer, pause_folds_in_the_boundary_instant)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    t.tick(10000);
    // Paused at 45 s without a tick at that instant: the fold keeps all 45 s.
    t.pause(45000);
    EXPECT_EQ(t.elapsedMs(), 45000u);
}

TEST(timer, tick_while_paused_adds_nothing)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    t.pause(30000);
    t.tick(60000);
    t.tick(90000);
    EXPECT_EQ(t.elapsedMs(), 30000u);
    EXPECT_EQ(t.state(), TimerState::Paused);
}

TEST(timer, resume_while_running_does_not_lose_time)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    t.tick(10000);
    t.resume(30000);   // no-op: already running
    t.tick(40000);
    EXPECT_EQ(t.elapsedMs(), 40000u);
}

TEST(timer, backwards_instant_adds_nothing_and_removes_nothing)
{
    BrushTimer t;
    t.start(100000, 0);
    t.tick(130000);
    EXPECT_EQ(t.elapsedMs(), 30000u);

    // An RTC correction hands back an earlier instant. The count must not run
    // backwards, and must not add anything either.
    t.tick(120000);
    EXPECT_EQ(t.elapsedMs(), 30000u);

    // The next honest instant counts from the last one that was actually used.
    t.tick(140000);
    EXPECT_EQ(t.elapsedMs(), 40000u);
}

TEST(timer, end_early_is_terminal_and_marked)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    t.tick(105000);
    t.endEarly(105000);

    EXPECT_EQ(t.state(), TimerState::Done);
    EXPECT_TRUE(t.endedEarly());
    EXPECT_EQ(t.quadrantsDone(), 3);
    EXPECT_EQ(t.elapsedMs(), 105000u);

    // A second long press cannot un-finish or re-time it.
    t.endEarly(110000);
    EXPECT_EQ(t.elapsedMs(), 105000u);
    EXPECT_TRUE(t.endedEarly());
}

TEST(timer, end_early_from_idle_is_a_no_op)
{
    // There is no session to end: ending one here would manufacture a
    // zero-second record.
    BrushTimer t;
    t.endEarly(5000);
    EXPECT_EQ(t.state(), TimerState::Idle);
    EXPECT_TRUE(!t.endedEarly());
    EXPECT_EQ(t.elapsedMs(), 0u);
}

TEST(timer, end_early_from_paused_folds_in_the_paused_instant)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    t.tick(60000);
    t.pause(60000);
    t.endEarly(90000);   // the paused stretch is still not counted
    EXPECT_EQ(t.state(), TimerState::Done);
    EXPECT_TRUE(t.endedEarly());
    EXPECT_EQ(t.elapsedMs(), 60000u);
    EXPECT_EQ(t.quadrantsDone(), 2);
}

TEST(timer, quadrants_done_counts_finished_quadrants)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    EXPECT_EQ(t.quadrantsDone(), 0);
    t.tick(29999);
    EXPECT_EQ(t.quadrantsDone(), 0);
    t.tick(30000);
    EXPECT_EQ(t.quadrantsDone(), 1);
    t.tick(60000);
    EXPECT_EQ(t.quadrantsDone(), 2);
    t.tick(90000);
    EXPECT_EQ(t.quadrantsDone(), 3);
    t.tick(119999);
    EXPECT_EQ(t.quadrantsDone(), 3);
    t.tick(120000);
    EXPECT_EQ(t.quadrantsDone(), 4);
}

TEST(timer, remaining_counts_down_and_stops_at_zero)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    EXPECT_EQ(t.remainingMs(), kSessionMs);
    t.tick(kQuadrantMs);
    EXPECT_EQ(t.remainingMs(), 90000u);
    t.tick(90000);
    EXPECT_EQ(t.remainingMs(), 30000u);
    t.tick(120000);
    EXPECT_EQ(t.remainingMs(), 0u);
}

TEST(timer, reset_returns_to_idle)
{
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    t.tick(100000);
    t.endEarly(100000);
    t.reset();

    EXPECT_EQ(t.state(), TimerState::Idle);
    EXPECT_TRUE(!t.isDone());
    EXPECT_TRUE(!t.endedEarly());
    EXPECT_EQ(t.elapsedMs(), 0u);
    EXPECT_EQ(t.remainingMs(), kSessionMs);
    EXPECT_EQ(t.quadrantIndex(), 0);

    // And a fresh session starts cleanly from the new instant.
    t.start(500000, 0);
    t.tick(530000);
    EXPECT_EQ(t.elapsedMs(), 30000u);
}

TEST(timer, quadrant_names)
{
    EXPECT_STR_EQ(BrushTimer::quadrantName(0), "Upper left");
    EXPECT_STR_EQ(BrushTimer::quadrantName(1), "Upper right");
    EXPECT_STR_EQ(BrushTimer::quadrantName(2), "Lower left");
    EXPECT_STR_EQ(BrushTimer::quadrantName(3), "Lower right");
}

TEST(timer, quadrant_name_out_of_range_is_empty_never_null)
{
    EXPECT_STR_EQ(BrushTimer::quadrantName(4), "");
    EXPECT_STR_EQ(BrushTimer::quadrantName(200), "");
}

TEST(timer, early_end_feeds_the_record_the_same_quadrants)
{
    // The session record is built straight from the timer's own counters, so the
    // two cannot disagree about how far the wearer got.
    BrushTimer t;
    t.start(0, 0);   // 0 ms of prep: these cases are about brushing, not the count
    t.tick(105000);
    t.endEarly(105000);

    brush::SessionRecord r;
    r.startedAt     = 1700000000ull;
    r.elapsedSec    = static_cast<uint16_t>(t.elapsedMs() / 1000u);
    r.quadrantsDone = t.quadrantsDone();
    r.endedEarly    = t.endedEarly();

    EXPECT_EQ(r.quadrantsDone, 3);
    EXPECT_TRUE(r.endedEarly);
    EXPECT_EQ(r.elapsedSec, 105);
}

TEST(timer, start_waits_out_the_get_ready_count)
{
    // P1: the press that starts a session cannot also be the instant the clock
    // starts - both hands are still busy. Three seconds of Prep, then Running.
    BrushTimer t;
    t.start(0);

    EXPECT_EQ(t.state(), TimerState::Prep);
    EXPECT_EQ(t.elapsedMs(), 0u);
    EXPECT_EQ(t.remainingMs(), kSessionMs);
    EXPECT_EQ(t.prepRemainingMs(0), 3000u);

    t.tick(1000);
    EXPECT_EQ(t.state(), TimerState::Prep);
    EXPECT_EQ(t.elapsedMs(), 0u);
    EXPECT_EQ(t.prepRemainingMs(1000), 2000u);

    t.tick(2999);
    EXPECT_EQ(t.state(), TimerState::Prep);
    EXPECT_EQ(t.prepRemainingMs(2999), 1u);

    t.tick(3000);
    EXPECT_EQ(t.state(), TimerState::Running);
    EXPECT_EQ(t.elapsedMs(), 0u);
    EXPECT_EQ(t.prepRemainingMs(3000), 0u);
}

TEST(timer, prep_time_is_never_brushed)
{
    // A tick that lands after the count ends starts the clock at the count's end,
    // not at the tick: the overshoot inside that one call is brushing time only
    // from the boundary.
    BrushTimer t;
    t.start(0);
    t.tick(3000);
    EXPECT_EQ(t.elapsedMs(), 0u);

    t.tick(33000);
    EXPECT_EQ(t.elapsedMs(), 30000u);
    EXPECT_EQ(t.quadrantIndex(), 1);

    // And pausing inside the count abandons the rest of it rather than freezing
    // it: resume goes straight to Running.
    BrushTimer u;
    u.start(0);
    u.tick(1000);
    u.pause(1000);
    EXPECT_EQ(u.state(), TimerState::Paused);
    EXPECT_EQ(u.prepRemainingMs(1000), 0u);
    u.resume(50000);
    EXPECT_EQ(u.state(), TimerState::Running);
    u.tick(51000);
    EXPECT_EQ(u.elapsedMs(), 1000u);
}

TEST(timer, ending_during_the_count_records_nothing_brushed)
{
    BrushTimer t;
    t.start(0);
    t.tick(1000);
    t.endEarly(1000);

    EXPECT_EQ(t.state(), TimerState::Done);
    EXPECT_TRUE(t.endedEarly());
    EXPECT_EQ(t.elapsedMs(), 0u);
    EXPECT_EQ(t.quadrantsDone(), 0);
}
