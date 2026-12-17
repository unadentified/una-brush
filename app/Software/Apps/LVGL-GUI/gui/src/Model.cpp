/**
 ******************************************************************************
 * @file    Model.cpp
 * @brief   GUI-side state - see Model.hpp. The link to the service process.
 ******************************************************************************
 */

#include <cstring>

#include "gui/MainScreen.hpp"
#include "gui/Model.hpp"

#include "SDK/GUI/Button.hpp"
#include "SDK/Kernel/KernelProviderGUI.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Port/LVGL/LvglPort.hpp"

#define LOG_MODULE_PRX      "Model"
#define LOG_MODULE_LEVEL    LOG_LEVEL_DEBUG
#include "SDK/UnaLogger/Logger.h"

namespace
{
/// How long a press has to be held to mean "end early" rather than "pause".
/// Long enough that a deliberate pause is never mistaken for an end, short
/// enough to feel like one gesture. Button.hpp: the screen owns this timing.
constexpr uint32_t kLongPressMs = 600u;
}  // namespace

Model::Model()
    : mScreen(nullptr)
    , mKernel(SDK::KernelProviderGUI::GetInstance().getKernel())
    , mState()
    , mHaveState(false)
    , mFace(Face::Timer)
    , mExportPending(false)
{
    // The port owns the kernel's lifecycle slot and forwards each event here, and
    // it is also what delivers the service's messages on the GUI thread.
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(this);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(this);
}

void Model::exitApp()
{
    LOG_INFO("Manually exiting the application\n");
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(nullptr);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(nullptr);

    // No return on the watch: the kernel stops the GUI process. In the
    // simulator this makes the port's frame loop return.
    mKernel.sys.exit();
}

// --- Commands to the service ---

void Model::requestState()
{
    SDK::send_msg<brush::Message::RequestState>(mKernel);
}

void Model::tap()
{
    SDK::send_msg<brush::Message::Tap>(mKernel);
}

void Model::longPress()
{
    SDK::send_msg<brush::Message::LongPress>(mKernel);
}

void Model::requestExport()
{
    SDK::send_msg<brush::Message::ExportCsv>(mKernel);
}

// --- Faces ---

void Model::setFace(Face face)
{
    if (face == mFace)
    {
        return;
    }
    mFace = face;

    // Entering Export asks the service for a fresh file, once per entry. The
    // face then shows "Exporting..." until the snapshot that answers it, so a
    // result latched from an earlier visit cannot be mistaken for this one.
    if (mFace == Face::Export)
    {
        mExportPending = true;
        requestExport();
    }

    if (mScreen != nullptr)
    {
        mScreen->redraw();
    }
}

void Model::nextFace()
{
    const uint8_t n = static_cast<uint8_t>(Face::Count);
    setFace(static_cast<Face>((static_cast<uint8_t>(mFace) + 1u) % n));
}

void Model::prevFace()
{
    const uint8_t n = static_cast<uint8_t>(Face::Count);
    setFace(static_cast<Face>((static_cast<uint8_t>(mFace) + n - 1u) % n));
}

// --- Buttons ---

bool Model::decodeKey(uint8_t code, Key& key, Edge& edge)
{
    namespace Btn = SDK::GUI::Button;

    struct Row
    {
        uint8_t code;
        Key     key;
        Edge    edge;
    };
    static const Row kRows[] = {
        {Btn::L1,         Key::L1, Edge::Click},
        {Btn::L1_PRESS,   Key::L1, Edge::Press},
        {Btn::L1_RELEASE, Key::L1, Edge::Release},
        {Btn::L2,         Key::L2, Edge::Click},
        {Btn::L2_PRESS,   Key::L2, Edge::Press},
        {Btn::L2_RELEASE, Key::L2, Edge::Release},
        {Btn::R1,         Key::R1, Edge::Click},
        {Btn::R1_PRESS,   Key::R1, Edge::Press},
        {Btn::R1_RELEASE, Key::R1, Edge::Release},
        {Btn::R2,         Key::R2, Edge::Click},
        {Btn::R2_PRESS,   Key::R2, Edge::Press},
        {Btn::R2_RELEASE, Key::R2, Edge::Release},
    };

    for (const Row& row : kRows)
    {
        if (row.code == code)
        {
            key  = row.key;
            edge = row.edge;
            return true;
        }
    }
    return false;
}

void Model::keyEvent(uint8_t code)
{
    Key  key;
    Edge edge;
    if (!decodeKey(code, key, edge))
    {
        return;   // L1R2 and anything else this screen does not bind
    }

    const uint32_t now = mKernel.sys.getTimeMs();
    KeyState&      st  = mKeys[static_cast<uint8_t>(key)];

    switch (edge)
    {
        case Edge::Press:
            st.down    = true;
            st.pressMs = now;
            break;

        case Edge::Click:
            // press -> click -> release: while the press is still down, this
            // click is the tail of it and the release will act. Acting here as
            // well is what started and immediately paused a session.
            if (!st.down)
            {
                onShortPress(key);   // a synthesised click, with no press pair
            }
            break;

        case Edge::Release:
            if (st.down)
            {
                st.down     = false;
                const uint32_t held = now - st.pressMs;
                if (held >= kLongPressMs)
                {
                    onLongPress(key);
                }
                else
                {
                    onShortPress(key);
                }
            }
            break;

        default:
            break;
    }
}

void Model::onShortPress(Key key)
{
    switch (key)
    {
        case Key::R1:
            // The service owns what a tap means: start, pause, resume, and
            // clearing a finished session.
            tap();
            break;

        case Key::L1: prevFace(); break;
        case Key::L2: nextFace(); break;

        // R2 short is nothing: R2 is the end/exit gesture and binding a short
        // press to it too would make an accidental tap leave the app.
        case Key::R2: break;

        default: break;
    }
}

void Model::onLongPress(Key key)
{
    switch (key)
    {
        case Key::R2:
            // End the session early while there is one; otherwise there is no
            // session to end and holding the same button leaves the app.
            if (mState.timerState == 1u /* Running */ || mState.timerState == 2u /* Paused */)
            {
                longPress();
            }
            else
            {
                exitApp();
            }
            break;

        // L1/L2 have no long-press action. The kernel reserves L2-hold for
        // music control (SDK guidance: do not bind it silently), and a long L1
        // must not end a session - R2 is the gesture that does.
        case Key::L1:
        case Key::L2:
        case Key::R1:
        default:
            break;
    }
}

// --- Lifecycle ---

void Model::onStart()
{
    LOG_INFO("started\n");
    requestState();
}

void Model::onFrame()
{
}

void Model::onResume()
{
    LOG_INFO("resumed\n");
    // Whatever happened while suspended, the display is stale.
    requestState();
}

void Model::onSuspend()
{
    LOG_INFO("suspended\n");
}

void Model::onStop()
{
    LOG_INFO("stopped\n");
}

// --- Service -> GUI ---

bool Model::customMessageHandler(SDK::MessageBase* message)
{
    if (message->getType() == brush::Message::STATE)
    {
        auto* msg = static_cast<brush::Message::State*>(message);

        // Field by field: MessageBase carries atomics and a non-copyable base,
        // so the struct cannot be assigned wholesale.
        mState.timerState    = msg->timerState;
        mState.quadrant      = msg->quadrant;
        mState.quadrantsDone = msg->quadrantsDone;
        mState.flags         = msg->flags;
        mState.elapsedMs     = msg->elapsedMs;
        mState.remainingMs   = msg->remainingMs;

        mState.streak     = msg->streak;
        mState.todayTicks = msg->todayTicks;
        mState.weekMask   = msg->weekMask;
        mState.lastHour   = msg->lastHour;
        mState.lastMinute = msg->lastMinute;
        mState.lastDayAge = msg->lastDayAge;

        mState.exportState = msg->exportState;
        mState.exportFail  = msg->exportFail;
        mState.exportRows  = msg->exportRows;

        mState.weekdayToday = msg->weekdayToday;

        mHaveState = true;

        // Any snapshot after the request closes the waiting state: the export
        // handler pushes its own snapshot when it is done.
        mExportPending = false;

        if (mScreen != nullptr)
        {
            mScreen->redraw();
        }
    }

    // Always true: these are one-way notifications and the sender does not read
    // the result, so reporting a failure would only add noise to its logs.
    return true;
}
