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

/**
 * The numeric values are part of the message contract: the GUI receives the
 * state as a byte, and the simulator scripts assert on it. Prep is 4 rather than
 * a value inserted after Idle so that Running/Paused/Done keep the numbers they
 * have always had.
 */
enum class TimerState : uint8_t
{
    Idle = 0,
    Running = 1,
    Paused = 2,
    Done = 3,
    Prep = 4,   ///< started, but the three-second get-ready count is still running
};

constexpr uint32_t kQuadrantMs    = 30000u;   ///< 30 s per quadrant
constexpr uint32_t kSessionMs     = 120000u;  ///< 4 x 30 s
constexpr uint8_t  kQuadrantCount = 4u;

/// The get-ready count between START and the first second of brushing. Two
/// hands are busy with a brush, so the press that starts a session cannot also
/// be the instant the clock starts: the wearer needs both hands back first.
constexpr uint32_t kPrepMs = 3000u;

class BrushTimer
{
public:
    /// Idle -> Prep at t = 0; Prep -> Running once `prepMs` has elapsed, driven
    /// by tick(). No-op in any other state.
    ///
    /// `prepMs` exists so a caller can start the machine straight from Running:
    /// the host tests that are about quadrant arithmetic pass 0 rather than
    /// threading a three-second count through every instant they inject. The
    /// service always takes the default.
    void start(uint64_t nowMs, uint32_t prepMs = kPrepMs);

    /// Running -> Paused, folding in the time up to nowMs so nothing is lost at
    /// the boundary. From Prep it goes straight to Paused and the rest of the
    /// get-ready count is abandoned: a wearer who pauses during the count has
    /// already stopped, and replaying three seconds on resume would be a wait
    /// they did not ask for. No-op in any other state.
    void pause(uint64_t nowMs);

    /// Paused -> Running. The paused stretch is not counted: the clock the
    /// elapsed count is measured from restarts here.
    void resume(uint64_t nowMs);

    /// Accumulates while Running, and finishes the session at kSessionMs.
    void tick(uint64_t nowMs);

    /// Terminal Done, folding in the time up to nowMs and marking the session
    /// as ended early. From Prep it ends with 0 s elapsed. No-op from Idle
    /// (there is no session to end) or Done.
    void endEarly(uint64_t nowMs);

    /// How much of the get-ready count is left, in ms; 0 in any state but Prep.
    /// Takes an instant rather than storing one, so the GUI can show a countdown
    /// that moves between snapshots.
    uint32_t prepRemainingMs(uint64_t nowMs) const noexcept;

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
    uint32_t   mPrepLeftMs = 0;   ///< get-ready count still to run, Prep only
    bool       mEndedEarly = false;
};

}  // namespace brush

#endif  // BRUSH_BRUSHTIMER_HPP
