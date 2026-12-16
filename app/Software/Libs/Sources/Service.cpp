/**
 ******************************************************************************
 * @file    Service.cpp
 * @brief   The service process - see Service.hpp for what it owns and why.
 *
 * MESSAGE OWNERSHIP, the one thing here that is easy to get silently wrong:
 * SDK::make_msg gives a reference count of 1 and MessageGuard releases it on
 * scope exit; sendMessage queues the message and takes its own reference. So a
 * message is allocated, filled, sent, and released by the guard - the pattern
 * the SDK's own apps and the sibling Smoke Quit app use.
 ******************************************************************************
 */

#include "Service.hpp"

#include "SDK/Messages/MessageGuard.hpp"

#define LOG_MODULE_PRX      "Service"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

namespace
{
/// How often the snapshot is re-pushed so the elapsed seconds advance on screen
/// while a session runs. The screen shows whole seconds, so four pushes a second
/// is more than enough and costs one small message each.
constexpr uint32_t kTickMs = 250u;
}  // namespace

Service::Service(SDK::Kernel& kernel)
    : mKernel(kernel)
    , mTime(kernel.sys)
    , mTick(kTickMs)
    , mGUIStarted(false)
{
    // A monotonic now: an RTC correction while the app runs cannot make the
    // session's start time or its elapsed count jump.
    mTime.init();
    // Inactive until the GUI starts; see onStartGUI().
    mTick.stop();
}

uint64_t Service::nowMs()
{
    return static_cast<uint64_t>(mKernel.sys.getTimeMs());
}

void Service::pushState()
{
    auto msg = SDK::make_msg<brush::Message::State>(mKernel);
    if (!msg)
    {
        LOG_WARNING("message pool exhausted; state not sent\n");
        return;
    }

    msg.send();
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

                default:
                    break;
            }

            mKernel.comm.releaseMessage(msg);
        }

        // Checked whether or not a message arrived: the wait above is a timeout,
        // not a sleep, so this loops about once a second and the tick still fires.
        if (mGUIStarted && mTick.tick())
        {
            pushState();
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
