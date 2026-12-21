/**
 ******************************************************************************
 * @file    Service.cpp
 * @brief   The service process - see Service.hpp for what it owns and why.
 *
 * MESSAGE OWNERSHIP, the one thing here that is easy to get silently wrong:
 * SDK::make_msg gives a reference count of 1 and MessageGuard releases it on
 * scope exit; sendMessage queues the message and takes its own reference. So a
 * message is allocated, filled, sent, and released by the guard - the pattern
 * the SDK's own apps and the sibling Smoke Quit app use. The vibro and buzzer
 * requests are the same pattern without the guard, since neither takes a result
 * worth inspecting.
 *
 * PUSHING: the snapshot is the GUI's only input, and the GUI cannot sleep while
 * messages keep arriving. So a tick pushes only while there is something moving
 * on screen (Running or Paused); Idle and Done push once, on the transition,
 * and then stay quiet until the next press. A press, an export, and the end of
 * a session always push, because those are exactly the moments the face has to
 * change.
 ******************************************************************************/

#include "Service.hpp"

#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"

#include "Csv.hpp"
#include "CsvFileDevice.hpp"
#include "Streak.hpp"

#define LOG_MODULE_PRX      "Service"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

namespace
{
/// How often the snapshot is re-pushed so the elapsed seconds advance on screen
/// while a session runs. The screen shows whole seconds, so four pushes a second
/// is more than enough and costs one small message each.
constexpr uint32_t kTickMs = 250u;

/// +-14 h: no real zone is wider, so an offset outside this is a bad clock, and
/// clamping keeps a nonsense value from moving the day boundary arbitrarily far.
constexpr int32_t kMaxOffsetMinutes = 840;

/// The end-of-session beep: three 150 ms notes at 66%, 100 ms apart. Five notes
/// in all (the silences are notes with volume 0), inside the 10 the pool allows.
constexpr uint32_t kEndBeepMs     = 150u;
/// What the backlight falls back to when nothing asks to keep it: the kernel's
/// own idle behaviour, five seconds, so a forgotten watch still sleeps.
constexpr uint32_t kBacklightAutoOffMs = 5000u;
constexpr uint32_t kEndGapMs      = 100u;
constexpr uint8_t  kEndBeepCount  = 3u;
constexpr uint8_t  kEndBeepVolume = 66u;

/// The session list as loaded for the faces and for the export. Static rather
/// than a local: 400 records is about 6 KB, which is more stack than this thread
/// has to spare, and the service loop is single-threaded so one array is enough.
brush::SessionRecord sRecords[brush::kSessionWindow];

}  // namespace

Service::Service(SDK::Kernel& kernel)
    : mKernel(kernel)
    , mFs(kernel.fs)
    , mTime(kernel.sys)
    , mTick(kTickMs)
    , mTimer()
    , mFile(kernel.fs)
    , mStore(mFile)
    , mFaces()
    , mFacesDay(0u)
    , mFacesValid(false)
    , mLocalOffset(0)
    , mOffsetKnown(false)
    , mTutorialPending(true)
    , mLastQuadrant(0u)
    , mEndNotified(false)
    , mExportState(brush::Message::EXPORT_NONE)
    , mExportFail(brush::Message::EXPORT_FAIL_NONE)
    , mExportRows(0u)
    , mStartedAt(0)
    , mRecorded(false)
    , mGUIStarted(false)
{
    // A monotonic now: an RTC correction while the app runs cannot make the
    // session's start time or its elapsed count jump.
    mTime.init();
    // Inactive until the GUI starts; see onStartGUI().
    mTick.stop();

    // Read once: the marker is written the first time the pages are finished,
    // and never removed, so the pages are a first run and not a launch dialog.
    mTutorialPending = !tutorialSeen();
}

bool Service::tutorialSeen() const
{
    return mFs.exist(brush::kTutorialMarkerPath);
}

void Service::markTutorialSeen()
{
    if (tutorialSeen())
    {
        mTutorialPending = false;
        return;
    }

    auto file = mFs.file(brush::kTutorialMarkerPath);
    if (!file || !file->open(true, true))
    {
        // Not fatal: the pages simply come back next launch. Say so rather than
        // pretending the marker landed.
        LOG_WARNING("could not open %s; the first-run pages stay armed\n",
                    brush::kTutorialMarkerPath);
        return;
    }

    const char marker[] = "1\n";
    std::size_t wrote = 0u;
    const bool ok = file->write(marker, sizeof marker - 1u, wrote);
    file->close();
    if (!ok || wrote != sizeof marker - 1u)
    {
        LOG_WARNING("could not write %s; the first-run pages stay armed\n",
                    brush::kTutorialMarkerPath);
        return;
    }

    mTutorialPending = false;
}

uint64_t Service::nowMs()
{
    return static_cast<uint64_t>(mKernel.sys.getTimeMs());
}

int32_t Service::localOffsetMinutes()
{
    if (mOffsetKnown)
    {
        return mLocalOffset;
    }

    // Cached from the first ask: the kernel folds the offset captured at init()
    // into getExpectedLocalTime(), and the answer cannot change for the life of
    // the process, so asking four times a second would only cost arithmetic.
    mOffsetKnown  = true;
    mLocalOffset  = 0;

    const std::time_t utc = mTime.getExpectedUTC();
    const std::tm     loc = mTime.getExpectedLocalTime(utc);

    const bool derived = (utc >= 0) && (loc.tm_year >= 70) &&
                         (loc.tm_mon >= 0) && (loc.tm_mon <= 11) &&
                         (loc.tm_mday >= 1) && (loc.tm_mday <= 31) &&
                         (loc.tm_hour >= 0) && (loc.tm_hour <= 23) &&
                         (loc.tm_min >= 0) && (loc.tm_min <= 59);

    if (!derived)
    {
        LOG_WARNING("local offset unavailable; using 0 min\n");
        return 0;
    }

    const uint64_t u      = static_cast<uint64_t>(utc);
    const int64_t  utcDay = static_cast<int64_t>(u / 86400u);
    const int32_t  utcMin = static_cast<int32_t>((u % 86400u) / 60u);

    const int64_t localDay = brush::civilDayIndex(loc.tm_year + 1900,
                                                  static_cast<uint32_t>(loc.tm_mon) + 1u,
                                                  static_cast<uint32_t>(loc.tm_mday));
    const int32_t localMin = loc.tm_hour * 60 + loc.tm_min;

    // Whole days between the two dates plus the difference in minute-of-day:
    // exact for any offset, since a civil day is exactly 1440 minutes.
    int32_t off = static_cast<int32_t>(localDay - utcDay) * 1440 + (localMin - utcMin);
    if (off > kMaxOffsetMinutes)
    {
        off = kMaxOffsetMinutes;
    }
    if (off < -kMaxOffsetMinutes)
    {
        off = -kMaxOffsetMinutes;
    }

    mLocalOffset = off;
    LOG_INFO("local offset %d min\n", static_cast<int>(off));
    return off;
}

uint16_t Service::loadRecords()
{
    return mStore.load(sRecords, brush::kSessionWindow);
}

void Service::refreshFaces(uint64_t nowEpochSec)
{
    const uint32_t today = brush::localDayIndex(nowEpochSec, localOffsetMinutes());

    // A day boundary moves the streak, the week grid's window and lastDayAge on
    // its own, so the cache is keyed on the local day as well as on "a session
    // was recorded". Everything else that changes needs no rebuild.
    if (mFacesValid && today == mFacesDay)
    {
        return;
    }

    const uint16_t n = loadRecords();
    mFaces      = brush::buildFacesView(sRecords, n, nowEpochSec, localOffsetMinutes());
    mFacesDay   = today;
    mFacesValid = true;
}

void Service::pushState()
{
    const uint64_t now = static_cast<uint64_t>(mTime.getExpectedUTC());
    refreshFaces(now);

    auto msg = SDK::make_msg<brush::Message::State>(mKernel);
    if (!msg)
    {
        LOG_WARNING("message pool exhausted; state not sent\n");
        return;
    }

    brush::Message::State& s = *msg;
    s.timerState    = static_cast<uint8_t>(mTimer.state());
    s.quadrant      = mTimer.quadrantIndex();
    s.quadrantsDone = mTimer.quadrantsDone();
    s.elapsedMs     = mTimer.elapsedMs();
    s.remainingMs   = mTimer.remainingMs();

    s.flags = 0;
    if (mTimer.isDone())
    {
        s.flags |= brush::Message::FLAG_DONE;
    }
    if (mTimer.endedEarly())
    {
        s.flags |= brush::Message::FLAG_ENDED_EARLY;
    }
    if (mTutorialPending)
    {
        s.flags |= brush::Message::FLAG_SHOW_TUTORIAL;
    }

    s.streak     = mFaces.streak;
    s.todayTicks = mFaces.todayTicks;
    s.weekMask   = mFaces.weekMask;
    s.lastHour   = mFaces.lastHour;
    s.lastMinute = mFaces.lastMinute;
    s.lastDayAge = mFaces.lastDayAge;

    s.exportState = mExportState;
    s.exportFail  = mExportFail;
    s.exportRows  = mExportRows;

    // The Week face prints weekday initials and the GUI has no clock, so the
    // one piece of calendar information it needs travels with the snapshot.
    // 1970-01-01 was a Thursday, so day index 0 is weekday 3 in a Monday-first
    // week and (index + 3) % 7 is the weekday for any local day index.
    const uint32_t today = brush::localDayIndex(now, localOffsetMinutes());
    s.weekdayToday = static_cast<uint8_t>((today + 3u) % 7u);

    // The three-second get-ready count travels as a figure, not as a deadline:
    // the GUI has no clock (see State::prepRemainingMs). It is measured against
    // the same monotonic millisecond clock the timer itself was fed, not the
    // epoch-second instant `now` that the calendar lines above need.
    const uint32_t prep = mTimer.prepRemainingMs(nowMs());
    s.prepRemainingMs = static_cast<uint16_t>(prep > 0xFFFFu ? 0xFFFFu : prep);

    msg.send();
}

void Service::notifyQuadrant(uint8_t quadrant)
{
    if (mLastQuadrant == quadrant)
    {
        return;   // never twice for the same quadrant
    }
    mLastQuadrant = quadrant;

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestVibroPlay>();
    if (msg == nullptr)
    {
        LOG_WARNING("message pool exhausted; vibration not sent\n");
        return;
    }

    msg->notesCount        = 1u;
    msg->notes[0].effect   = static_cast<uint8_t>(
        SDK::Message::RequestVibroPlay::Effect::SHARP_CLICK_100);
    msg->notes[0].pause    = 0u;

    mKernel.comm.sendMessage(msg);
    mKernel.comm.releaseMessage(msg);

    LOG_INFO("haptic: quadrant %u\n", static_cast<unsigned>(quadrant));
}

/// Hold the glass lit for the whole session. A two-minute timer that dims after
/// five seconds is a timer you cannot glance at while brushing, which is the only
/// moment it matters.
void Service::holdBacklight(bool on, uint8_t brightness)
{
    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestBacklightSet>();
    if (msg == nullptr)
    {
        LOG_WARNING("message pool exhausted; backlight not set\n");
        return;
    }

    msg->brightness       = on ? brightness : 100u;
    msg->autoOffTimeoutMs = on ? 0u : kBacklightAutoOffMs;
    mKernel.comm.sendMessage(msg);
    mKernel.comm.releaseMessage(msg);

    if (on)
    {
        LOG_INFO("backlight: held on at %u\n", static_cast<unsigned>(brightness));
    }
    else
    {
        LOG_INFO("backlight: auto-off\n");
    }
}

void Service::notifyDone()
{
    if (mEndNotified)
    {
        return;   // one beep per session, however it ended
    }
    mEndNotified = true;

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestBuzzerPlay>();
    if (msg == nullptr)
    {
        LOG_WARNING("message pool exhausted; beep not sent\n");
        return;
    }

    uint32_t n = 0u;
    for (uint8_t i = 0u; i < kEndBeepCount; ++i)
    {
        msg->notes[n].time      = kEndBeepMs;
        msg->notes[n].volume    = kEndBeepVolume;
        msg->notes[n].frequency = 0u;   // the kernel's own tone
        ++n;
        if (i + 1u < kEndBeepCount)
        {
            msg->notes[n].time      = kEndGapMs;
            msg->notes[n].volume    = 0u;   // a silence, not a quiet note
            msg->notes[n].frequency = 0u;
            ++n;
        }
    }
    msg->notesCount = n;

    mKernel.comm.sendMessage(msg);
    mKernel.comm.releaseMessage(msg);

    LOG_INFO("buzzer: end\n");

    // And a longer vibration than a quadrant change: the wrist is the part that
    // is not looking at the glass, and a two-minute session deserves an end that
    // can be felt from the other side of the room.
    auto* vib = mKernel.comm.allocateMessage<SDK::Message::RequestVibroPlay>();
    if (vib == nullptr)
    {
        LOG_WARNING("message pool exhausted; end vibration not sent\n");
        return;
    }
    vib->notesCount      = 1u;
    vib->notes[0].effect = static_cast<uint8_t>(
        SDK::Message::RequestVibroPlay::Effect::ALERT_750MS_100);
    vib->notes[0].pause  = 0u;
    mKernel.comm.sendMessage(vib);
    mKernel.comm.releaseMessage(vib);

    LOG_INFO("haptic: end\n");
}

void Service::onTap()
{
    const uint64_t now = nowMs();

    switch (mTimer.state())
    {
        case brush::TimerState::Idle:
            mTimer.start(now);
            mStartedAt = static_cast<uint64_t>(mTime.getExpectedUTC());
            mRecorded  = false;
            // A new session starts on quadrant 0, which is where the wearer
            // already is: no vibration for it, and a fresh end-of-session beep.
            mLastQuadrant = 0u;
            mEndNotified  = false;
            // Dimmer than the maximum: see holdBacklight. The count and the
            // countdown are both in the biggest type on the glass, so 60 % is
            // legible from the doorway without being a lamp in the face.
            holdBacklight(true, 60u);
            break;

        case brush::TimerState::Running:
            mTimer.pause(now);
            // A paused timer is not being looked at: let the glass behave.
            holdBacklight(false);
            break;

        case brush::TimerState::Paused:
            mTimer.resume(now);
            holdBacklight(true, 60u);
            break;

        // A finished session is cleared by the next press, so the wearer can
        // start another one without leaving the face.
        case brush::TimerState::Done:
            mTimer.reset();
            mRecorded     = false;
            mLastQuadrant = 0u;
            mEndNotified  = false;
            holdBacklight(false);
            break;

        default:
            break;
    }

    pushState();
}

void Service::onLongPress()
{
    mTimer.endEarly(nowMs());
    holdBacklight(false);
    if (mTimer.isDone())
    {
        recordSession();
        notifyDone();
    }
    pushState();
}

void Service::recordSession()
{
    if (mRecorded)
    {
        return;
    }

    // BACK during the get-ready count, or a session ended inside its first
    // second, is a second thought, not a brush: the record would say 0 s and
    // still tick today's half-day and extend the streak, so a mis-press would
    // edit the wearer's history. A zero-second brush is not recorded, and the
    // faces and streak ignore any such line an older build left behind.
    const uint32_t elapsedSec = mTimer.elapsedMs() / 1000u;
    if (elapsedSec == 0u)
    {
        mRecorded = true;
        LOG_INFO("session: nothing brushed; not recorded\n");
        return;
    }

    brush::SessionRecord rec;
    rec.startedAt     = mStartedAt;
    rec.elapsedSec    = static_cast<uint16_t>(elapsedSec);
    rec.quadrantsDone = mTimer.quadrantsDone();
    rec.endedEarly    = mTimer.endedEarly();

    // One attempt, not a retry loop: a file that will not write will not start
    // writing on the next tick, and the wearer should not see the count stall.
    mRecorded = true;

    if (!mStore.append(rec))
    {
        LOG_WARNING("could not write the session to %s\n", brush::kSessionsPath);
        return;
    }

    LOG_INFO("session: %u s, %u quadrants, %s\n",
             static_cast<unsigned>(rec.elapsedSec),
             static_cast<unsigned>(rec.quadrantsDone),
             rec.endedEarly ? "ended early" : "full");

    // The four faces are one session behind now: the next snapshot reloads.
    mFacesValid = false;
}

void Service::onExportCsv()
{
    const uint16_t n = loadRecords();
    mExportRows = 0u;

    if (!mStore.loadOk())
    {
        // The list itself is unreadable. That is not an empty history, and it is
        // not a write problem either: the export never got as far as a file.
        mExportState = brush::Message::EXPORT_FAIL;
        mExportFail  = brush::Message::EXPORT_FAIL_NO_SESSIONS;
        LOG_WARNING("export: failed (%s)\n", "no-sessions");
        pushState();
        return;
    }

    brush::CsvFileDevice out(mKernel.fs);
    bool ok = out.open();
    std::size_t wrote = 0u;
    if (ok)
    {
        wrote = brush::writeCsv(sRecords, n, localOffsetMinutes(), out);
        ok    = (wrote > 0u) && out.close();
    }

    if (!ok)
    {
        // A half-written file must not look like a finished export.
        out.discard();
        mExportState = brush::Message::EXPORT_FAIL;
        mExportFail  = brush::Message::EXPORT_FAIL_WRITE;
        LOG_WARNING("export: failed (%s)\n", "write");
        pushState();
        return;
    }

    // Zero rows is a valid export: the header alone, and the face says so.
    mExportState = brush::Message::EXPORT_OK;
    mExportFail  = brush::Message::EXPORT_FAIL_NONE;
    mExportRows  = n;

    LOG_INFO("export: wrote %u rows to %s\n", static_cast<unsigned>(n), brush::kCsvPath);
    pushState();
}

void Service::run()
{
    LOG_INFO("thread started\n");

    while (true)
    {
        SDK::MessageBase* msg = nullptr;
        if (mKernel.comm.getMessage(msg, 1000))
        {
            switch (msg->getType())
            {
                case SDK::MessageType::COMMAND_APP_STOP:
                    LOG_INFO("Force exit from the application\n");
                    // Release the message: this is the last event we will see.
                    mKernel.comm.releaseMessage(msg);
                    return;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN:
                    LOG_INFO("GUI is now running\n");
                    onStartGUI();
                    break;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                    LOG_INFO("GUI has stopped\n");
                    onStopGUI();
                    break;

                case brush::Message::REQUEST_STATE:
                    pushState();
                    break;

                case brush::Message::TAP:
                    onTap();
                    break;

                case brush::Message::LONG_PRESS:
                    onLongPress();
                    break;

                case brush::Message::TUTORIAL_DONE:
                    markTutorialSeen();
                    pushState();
                    break;

                case brush::Message::EXPORT_CSV:
                    onExportCsv();
                    break;

                default:
                    break;
            }

            mKernel.comm.releaseMessage(msg);
        }

        // Checked whether or not a message arrived: the wait above is a timeout,
        // not a sleep, so this loops about once a second and the tick still fires.
        if (mGUIStarted && mTick.tick())
        {
            const brush::TimerState before    = mTimer.state();
            const uint8_t           quadBefore = mTimer.quadrantIndex();

            mTimer.tick(nowMs());

            const brush::TimerState after = mTimer.state();

            if (after == brush::TimerState::Running || after == brush::TimerState::Paused)
            {
                // Only a running timer can advance the quadrant, and the check
                // is on the running state so a paused session can never buzz.
                if (after == brush::TimerState::Running && mTimer.quadrantIndex() != quadBefore)
                {
                    notifyQuadrant(mTimer.quadrantIndex());
                }
                pushState();
            }
            else if (after != before)
            {
                // The two minutes are up: record the session, beep once, push
                // the final snapshot. After this the tick stays quiet until the
                // wearer presses again.
                if (after == brush::TimerState::Done)
                {
                    recordSession();
                    notifyDone();
                    holdBacklight(false);
                }
                pushState();
            }
        }
    }
}

void Service::onStartGUI()
{
    LOG_INFO("GUI started\n");
    mGUIStarted = true;
    mTick.start();
    pushState();
}

void Service::onStopGUI()
{
    LOG_INFO("GUI stopped\n");
    mGUIStarted = false;
    mTick.stop();
}
