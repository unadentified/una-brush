/**
 ******************************************************************************
 * @file    Messages.hpp
 * @brief   The app's own message contract between the GUI process and the
 *          service process.
 *
 * The GUI never reads the session file and never runs the timer: the service
 * owns both and pushes a finished snapshot. That split keeps the GUI process
 * simple enough to redraw on a 240x240 panel and puts the state machine that
 * decides whether a session was recorded in one place the host tests can reach.
 *
 * The two GUI -> Service actions are the wearer's own presses. A short press is
 * TAP; the screen derives a long press from the press/release pair (the SDK
 * sends both, and Button.hpp says explicitly that a long press is not a code of
 * its own), so the service is told which of the two happened rather than having
 * to time anything itself.
 *
 * All messages ride the kernel's pool, hence the size ceiling. The static_assert
 * turns "the message silently failed to allocate on the device" into a compile
 * error.
 ******************************************************************************
 */

#ifndef BRUSH_MESSAGES_HPP
#define BRUSH_MESSAGES_HPP

#include <cstdint>

#include "SDK/Messages/MessageBase.hpp"
#include "SDK/Messages/MessageTypes.hpp"

#pragma pack(push, 4)

namespace brush
{
namespace Message
{

// --- GUI -> Service ---
constexpr SDK::MessageType::Type REQUEST_STATE = 0x00000001;  // "send me the current snapshot"
constexpr SDK::MessageType::Type TAP           = 0x00000002;  // start / pause / resume
constexpr SDK::MessageType::Type LONG_PRESS    = 0x00000003;  // end the session early
constexpr SDK::MessageType::Type EXPORT_CSV    = 0x00000004;  // write sessions.csv, report back
constexpr SDK::MessageType::Type TUTORIAL_DONE = 0x00000005;  // the first-run pages were read

// --- Service -> GUI ---
constexpr SDK::MessageType::Type STATE = 0x00000010;

enum StateFlags : uint8_t {
    FLAG_ENDED_EARLY = 1 << 0,  // the session was ended before the two minutes were up
    FLAG_DONE        = 1 << 1,  // the timer reached Done (full or early)
    FLAG_SHOW_TUTORIAL = 1 << 2,  // this is the first start: read the pages first
};

/// What the last export did. Latched: it stays on the face until the next
/// export, so a redraw (or a REQUEST_STATE) does not have to remember it.
enum ExportState : uint8_t {
    EXPORT_NONE = 0,  // nothing has been exported this run
    EXPORT_OK   = 1,  // sessions.csv holds the whole list
    EXPORT_FAIL = 2,  // see exportFail
};

enum ExportFail : uint8_t {
    EXPORT_FAIL_NONE          = 0,
    EXPORT_FAIL_NO_SESSIONS   = 1,  // the session list could not be read at all
    EXPORT_FAIL_WRITE         = 2,  // the file could not be opened or written
};

struct RequestState : public SDK::MessageBase
{
    RequestState() : SDK::MessageBase(REQUEST_STATE) {}
};
static_assert(sizeof(RequestState) <= 216, "RequestState exceeds the message pool");

struct Tap : public SDK::MessageBase
{
    Tap() : SDK::MessageBase(TAP) {}
};
static_assert(sizeof(Tap) <= 216, "Tap exceeds the message pool");

struct LongPress : public SDK::MessageBase
{
    LongPress() : SDK::MessageBase(LONG_PRESS) {}
};
static_assert(sizeof(LongPress) <= 216, "LongPress exceeds the message pool");

struct ExportCsv : public SDK::MessageBase
{
    ExportCsv() : SDK::MessageBase(EXPORT_CSV) {}
};

/// The wearer has read the first-run pages (or skipped them). The service writes
/// the marker, so the pages never come back - a tutorial on every launch is a
/// dialog, not a tutorial.
struct TutorialDone : public SDK::MessageBase
{
    TutorialDone() : SDK::MessageBase(TUTORIAL_DONE) {}
};
static_assert(sizeof(TutorialDone) <= 216, "TutorialDone exceeds the message pool");
static_assert(sizeof(ExportCsv) <= 216, "ExportCsv exceeds the message pool");

/**
 * @brief Everything the four faces draw, pre-computed by the service.
 *
 * Numbers, not a clock: the screen never asks what time it is and never
 * subtracts, so a slow or drifting watch clock cannot make two figures on the
 * same screen disagree. The Today/Week/Export figures come from
 * brush::buildFacesView, the export ones from the last export the service ran.
 *
 * The first six fields are the stub screen's; they keep their order and their
 * meaning. The rest were appended for the later faces, so a screen that predates
 * them still reads the fields it knows.
 */
struct State : public SDK::MessageBase
{
    uint8_t  timerState;     // brush::TimerState as a byte: 0 Idle, 1 Running, 2 Paused, 3 Done
    uint8_t  quadrant;       // 0..3, the quadrant being brushed
    uint8_t  quadrantsDone;  // 0..4, the finished ones
    uint8_t  flags;          // StateFlags

    uint32_t elapsedMs;      // paused time excluded
    uint32_t remainingMs;    // to the end of the two minutes; 0 when Done

    uint16_t streak;         // consecutive days ending today; 0 when today has none
    uint8_t  todayTicks;     // bit0 a session today, bit1 one of them in the evening
    uint32_t weekMask;       // 28 bits over 14 days, oldest first: 2i morning, 2i+1 evening
    uint8_t  lastHour;       // local hour of the newest session (0 when there is none)
    uint8_t  lastMinute;     // local minute of the newest session
    uint8_t  lastDayAge;     // 0 today, 1 yesterday, 255 no recent session
    uint8_t  exportState;    // ExportState
    uint8_t  exportFail;     // ExportFail, meaningful when exportState == EXPORT_FAIL
    uint16_t exportRows;     // rows written by the last successful export

    /**
     * @brief The weekday of today, 0 = Monday .. 6 = Sunday.
     *
     * The GUI has no clock and must not do date arithmetic, but the Week face
     * has to print the initial of each of its 14 rows. The service already
     * computes the local day index (days since 1970-01-01, a Thursday), so the
     * weekday is (dayIndex + 3) % 7: index 0 is Thursday, which is 3 in a
     * Monday-first week. Day i of the Week grid, counting back from today, is
     * then (weekdayToday + i + 1) % 7 - the +1 is the 14-day grid's offset,
     * since 14 is a whole number of weeks and day 13 is today.
     */
    uint8_t  weekdayToday;

    /**
     * @brief The get-ready count still to run, in ms; 0 unless timerState is Prep.
     *
     * Appended rather than placed beside remainingMs so every field a screen
     * that predates it reads keeps its offset: the struct is copied to the GUI
     * as bytes.
     */
    uint16_t prepRemainingMs;

    State()
        : SDK::MessageBase(STATE)
        , timerState(0)
        , quadrant(0)
        , quadrantsDone(0)
        , flags(0)
        , elapsedMs(0)
        , remainingMs(0)
        , streak(0)
        , todayTicks(0)
        , weekMask(0)
        , lastHour(0)
        , lastMinute(0)
        , lastDayAge(0)
        , exportState(EXPORT_NONE)
        , exportFail(EXPORT_FAIL_NONE)
        , exportRows(0)
        , weekdayToday(0)
        , prepRemainingMs(0)
    {
    }
};
static_assert(sizeof(State) <= 216, "State exceeds the message pool");

}  // namespace Message
}  // namespace brush

#pragma pack(pop)

#endif  // BRUSH_MESSAGES_HPP
