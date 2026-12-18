/**
 ******************************************************************************
 * @file    Service.hpp
 * @brief   The service process: owns the brushing timer, the session file and
 *          the CSV export, and answers the screen's presses.
 *
 * The service is the single owner of everything that can be lost: the running
 * timer, the start time, and the one line that records a finished session. The
 * screen never reads a file and never runs a clock; it receives a snapshot that
 * already holds every figure the four faces draw.
 ******************************************************************************/

#ifndef BRUSH_SERVICE_HPP
#define BRUSH_SERVICE_HPP

#include <cstdint>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Metrics/MonotonicTime.hpp"
#include "SDK/Timer/Timer.hpp"

#include "BrushTimer.hpp"
#include "Faces.hpp"
#include "Messages.hpp"
#include "Session.hpp"
#include "SessionFileDevice.hpp"

namespace brush
{
/// The first-run marker, in the app's own root beside sessions.jsonl: its
/// absence is the only thing that makes the tutorial appear, and the pages
/// write it once so they are a first run and not a launch dialog.
constexpr const char* kTutorialMarkerPath = "tutorial.seen";
}  // namespace brush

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

    /// Write the whole session list to kCsvPath as CSV and latch the outcome
    /// into the snapshot the export face draws.
    void onExportCsv();

    /// One short vibration for a quadrant the wearer has just started.
    void notifyQuadrant(uint8_t quadrant);

    /// The end-of-session beep. Once per session.
    void notifyDone();

    /// Hold the glass lit, at `brightness` of the kernel's maximum, or hand it
    /// back to the idle timeout. The brush dims to 60 rather than the maximum:
    /// the face is watched for two minutes at a time in a bathroom at night, and
    /// full brightness at arm's length is the one setting that hurts.
    void holdBacklight(bool on, uint8_t brightness = 100u);

    /// The local frame, in minutes east of UTC, derived once from the kernel's
    /// clock and its captured offset, then cached. 0 when it cannot be derived.
    int32_t localOffsetMinutes();

    /// Load the session list into the file-static array below. Newest first.
    uint16_t loadRecords();

    /// Rebuild mFaces when a session was recorded or the local day has changed.
    void refreshFaces(uint64_t nowEpochSec);

    /// The first-run marker: absent means this is the first start, so the
    /// snapshot carries FLAG_SHOW_TUTORIAL and the GUI reads its pages first.
    bool tutorialSeen() const;
    void markTutorialSeen();

    /// Milliseconds on the monotonic kernel clock the timer is driven by.
    uint64_t nowMs();

    SDK::Kernel&                                       mKernel;
    SDK::Interface::IFileSystem&                       mFs;
    SDK::Metric::MonotonicTime<SDK::Interface::ISystem> mTime;
    SDK::Timer                                         mTick;

    brush::BrushTimer      mTimer;
    brush::SessionFileDevice mFile;
    brush::SessionStore    mStore;

    /// The last view the four faces were drawn from, and the local day it was
    /// built for. Rebuilt on a recorded session or a day change, never per tick.
    brush::FacesView mFaces;
    uint32_t         mFacesDay;
    bool             mFacesValid;

    int32_t mLocalOffset;   ///< cached result of localOffsetMinutes()
    bool    mOffsetKnown;

    bool    mTutorialPending;  ///< first start: the pages have not been read

    uint8_t mLastQuadrant;  ///< the quadrant the last vibration announced
    bool    mEndNotified;   ///< the end-of-session beep has fired

    uint8_t  mExportState;  ///< brush::Message::ExportState
    uint8_t  mExportFail;   ///< brush::Message::ExportFail
    uint16_t mExportRows;   ///< rows the last successful export wrote

    uint64_t mStartedAt;   ///< epoch seconds the current session began at
    bool     mRecorded;    ///< the finished session has been written

    bool mGUIStarted;
};

#endif  // BRUSH_SERVICE_HPP
