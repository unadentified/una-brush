/**
 ******************************************************************************
 * @file    BrushTimer.cpp
 * @brief   The timer state machine - see BrushTimer.hpp for the semantics.
 ******************************************************************************
 */

#include "BrushTimer.hpp"

namespace brush
{

void BrushTimer::fold(uint64_t nowMs)
{
    if (mState != TimerState::Running)
    {
        return;
    }

    // An RTC correction can hand us an instant before the last one. That must
    // not make the count run backwards, and it must not add anything either, so
    // the reference instant stays where it was and the next honest tick counts
    // from there.
    if (nowMs > mLastMs)
    {
        const uint64_t delta = nowMs - mLastMs;
        const uint64_t total = static_cast<uint64_t>(mElapsedMs) + delta;
        mElapsedMs = (total >= kSessionMs) ? kSessionMs : static_cast<uint32_t>(total);
        mLastMs    = nowMs;
    }

    if (mElapsedMs >= kSessionMs)
    {
        mState = TimerState::Done;
    }
}

void BrushTimer::start(uint64_t nowMs)
{
    if (mState != TimerState::Idle)
    {
        return;
    }

    mState      = TimerState::Running;
    mLastMs     = nowMs;
    mElapsedMs  = 0;
    mEndedEarly = false;
}

void BrushTimer::pause(uint64_t nowMs)
{
    if (mState != TimerState::Running)
    {
        return;
    }

    // Fold first: the boundary instant counts, so pausing at 45.0 s keeps 45.0 s
    // rather than whatever the last tick saw.
    fold(nowMs);

    if (mState == TimerState::Running)
    {
        mState = TimerState::Paused;
    }
}

void BrushTimer::resume(uint64_t nowMs)
{
    if (mState != TimerState::Paused)
    {
        return;
    }

    // The reference instant moves to now, which is what excludes the paused
    // stretch from the count.
    mState  = TimerState::Running;
    mLastMs = nowMs;
}

void BrushTimer::tick(uint64_t nowMs)
{
    fold(nowMs);
}

void BrushTimer::endEarly(uint64_t nowMs)
{
    if (mState != TimerState::Running && mState != TimerState::Paused)
    {
        return;
    }

    fold(nowMs);

    mState      = TimerState::Done;
    mEndedEarly = true;
}

void BrushTimer::reset()
{
    mState      = TimerState::Idle;
    mLastMs     = 0;
    mElapsedMs  = 0;
    mEndedEarly = false;
}

uint32_t BrushTimer::remainingMs() const noexcept
{
    if (mState == TimerState::Done)
    {
        return 0;
    }
    return kSessionMs - mElapsedMs;
}

uint8_t BrushTimer::quadrantIndex() const noexcept
{
    // Inclusive boundaries: at exactly 30 s the wearer is in quadrant 1, not
    // still in quadrant 0.
    if (mElapsedMs >= 3u * kQuadrantMs)
    {
        return 3u;
    }
    if (mElapsedMs >= 2u * kQuadrantMs)
    {
        return 2u;
    }
    if (mElapsedMs >= kQuadrantMs)
    {
        return 1u;
    }
    return 0u;
}

uint8_t BrushTimer::quadrantsDone() const noexcept
{
    const uint32_t done = mElapsedMs / kQuadrantMs;
    return static_cast<uint8_t>(done > kQuadrantCount ? kQuadrantCount : done);
}

const char* BrushTimer::quadrantName(uint8_t index) noexcept
{
    switch (index)
    {
        case 0u: return "Upper left";
        case 1u: return "Upper right";
        case 2u: return "Lower left";
        case 3u: return "Lower right";
        default: return "";
    }
}

}  // namespace brush
