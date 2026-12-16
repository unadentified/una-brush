/**
 ******************************************************************************
 * @file    Service.hpp
 * @brief   The service process: owns the brushing timer and the session file,
 *          and answers the screen's presses.
 *
 * The service is the single owner of everything that can be lost: the running
 * timer, the start time, and the one line that records a finished session. The
 * screen never reads a file and never runs a clock; it receives a snapshot.
 ******************************************************************************
 */

#ifndef BRUSH_SERVICE_HPP
#define BRUSH_SERVICE_HPP

#include <cstdint>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Metrics/MonotonicTime.hpp"
#include "SDK/Timer/Timer.hpp"

#include "BrushTimer.hpp"
#include "Messages.hpp"
#include "Session.hpp"
#include "SessionFileDevice.hpp"

class Service
{
public:
    explicit Service(SDK::Kernel& kernel);
    ~Service() = default;

    /// Runs until COMMAND_APP_STOP. Does not return otherwise.
    void run();

private:
    void onStartGUI();
    void onStopGUI();

    /// Send the current snapshot to the GUI.
    void pushState();

    /// A short press: start, pause, resume - or clear a finished session.
    void onTap();

    /// A long press: end the session early.
    void onLongPress();

    /// Write the one line that records the session that just finished. Once per
    /// session: the tick keeps calling this until the timer is cleared.
    void recordSession();

    /// Milliseconds on the monotonic kernel clock the timer is driven by.
    uint64_t nowMs();

    SDK::Kernel&                                       mKernel;
    SDK::Metric::MonotonicTime<SDK::Interface::ISystem> mTime;
    SDK::Timer                                         mTick;

    brush::BrushTimer      mTimer;
    brush::SessionFileDevice mFile;
    brush::SessionStore    mStore;

    uint64_t mStartedAt;   ///< epoch seconds the current session began at
    bool     mRecorded;    ///< the finished session has been written

    bool mGUIStarted;
};

#endif  // BRUSH_SERVICE_HPP
