/**
 ******************************************************************************
 * @file    BrushTimer.hpp
 * @brief   The two-minute, four-quadrant brushing timer, as a pure state
 *          machine with no clock of its own.
 *
 * Every method takes `nowMs`. The timer never reads a time source, so the host
 * tests inject every instant and no test sleeps. That is also what lets the
 * service drive it from whatever clock the kernel happens to offer.
 *
 * This header includes only the C++ standard library: it must compile on the
 * host with no SDK and no watch toolchain.
 ******************************************************************************
 */

#ifndef BRUSH_BRUSHTIMER_HPP
#define BRUSH_BRUSHTIMER_HPP

#include <cstdint>

namespace brush
{

enum class TimerState : uint8_t
{
    Idle = 0,
    Running,
    Paused,
    Done,
};

constexpr uint32_t kQuadrantMs    = 30000u;   ///< 30 s per quadrant
constexpr uint32_t kSessionMs     = 120000u;  ///< 4 x 30 s
constexpr uint8_t  kQuadrantCount = 4u;

class BrushTimer
{
public:
    /// Idle -> Running at t = 0. No-op in any other state.
    void start(uint64_t nowMs);

    /// Running -> Paused, folding in the time up to nowMs so nothing is lost at
    /// the boundary. No-op unless Running.
    void pause(uint64_t nowMs);

    /// Paused -> Running. The paused stretch is not counted: the clock the
    /// elapsed count is measured from restarts here.
    void resume(uint64_t nowMs);

    /// Accumulates while Running, and finishes the session at kSessionMs.
    void tick(uint64_t nowMs);

    /// Terminal Done, folding in the time up to nowMs and marking the session
    /// as ended early. No-op from Idle (there is no session to end) or Done.
    void endEarly(uint64_t nowMs);

    /// Back to Idle, every counter zero.
    void reset();

    TimerState state() const noexcept { return mState; }
    bool       isDone() const noexcept { return mState == TimerState::Done; }
    bool       endedEarly() const noexcept { return mEndedEarly; }

    /// Paused time excluded; never above kSessionMs.
    uint32_t elapsedMs() const noexcept { return mElapsedMs; }

    /// kSessionMs - elapsedMs(), and 0 once the session is Done.
    uint32_t remainingMs() const noexcept;

    /// 0..3: the quadrant being brushed. 3 as soon as 90 s are up, and for a
    /// session that finished the full two minutes.
    uint8_t quadrantIndex() const noexcept;

    /// min(4, elapsedMs / 30000): the quadrants that are finished.
    uint8_t quadrantsDone() const noexcept;

    /// "Upper left", "Upper right", "Lower left", "Lower right"; "" for any
    /// other index (never nullptr).
    static const char* quadrantName(uint8_t index) noexcept;

private:
    /// Add the running time up to nowMs, clamped at kSessionMs, and finish the
    /// session when the two minutes are up.
    void fold(uint64_t nowMs);

    TimerState mState      = TimerState::Idle;
    uint64_t   mLastMs     = 0;   ///< the instant elapsedMs() was last measured at
    uint32_t   mElapsedMs  = 0;   ///< brushing time, paused stretches excluded
    bool       mEndedEarly = false;
};

}  // namespace brush

#endif  // BRUSH_BRUSHTIMER_HPP
