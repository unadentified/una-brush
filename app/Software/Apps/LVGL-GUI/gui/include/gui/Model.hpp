/**
 ******************************************************************************
 * @file    Model.hpp
 * @brief   GUI-side state: the link to the service process and to the screen.
 *
 * The model holds the last snapshot the service pushed, forwards it to the
 * screen, and turns the four button codes into the two actions the contract has.
 * It owns no timer: the long press is the only timing here, and it is measured
 * between the press and release codes the SDK already sends (Button.hpp: "Long
 * press is not a code of its own: a screen derives it from the press/release
 * pair with its own timing").
 ******************************************************************************
 */

#ifndef GUI_MODEL_HPP
#define GUI_MODEL_HPP

#include <cstdint>

#include "SDK/Interfaces/ICustomMessageHandler.hpp"
#include "SDK/Interfaces/IGuiLifeCycleCallback.hpp"
#include "SDK/Kernel/Kernel.hpp"

#include "Messages.hpp"

class MainScreen;

class Model : public SDK::Interface::IGuiLifeCycleCallback,
              public SDK::Interface::ICustomMessageHandler
{
public:
    Model();

    /// The screen that receives model events. Exactly one is bound at a time.
    void bind(MainScreen* screen) { mScreen = screen; }

    /// Exit the application.
    void exitApp();

    /// One button code, as the kernel delivers it. Acts on the press/release
    /// pair for the click, so a short press fires once and a long press ends
    /// the session instead.
    void keyEvent(uint8_t code);

    /// Ask the service for the current snapshot (on start, resume, screen open).
    void requestState();

    const brush::Message::State& state() const { return mState; }
    bool haveState() const { return mHaveState; }

protected:
    MainScreen* mScreen;   ///< The screen on display

    // IGuiLifeCycleCallback: the kernel's lifecycle, forwarded by the port.
    void onStart() override;
    void onFrame() override;
    void onResume() override;
    void onSuspend() override;
    void onStop() override;

    // ICustomMessageHandler: the service's messages, delivered on the GUI thread.
    bool customMessageHandler(SDK::MessageBase* message) override;

private:
    void tap();
    void longPress();

    const SDK::Kernel&        mKernel;      ///< The GUI process's kernel interface
    brush::Message::State     mState;       ///< Copied out of the last STATE message
    bool                      mHaveState;

    bool     mPressed;        ///< a press code is down and not yet released
    bool     mReleaseHandled; ///< the release already fired; the click behind it must not
    uint32_t mPressMs;        ///< monotonic ms at the press
};

#endif  // GUI_MODEL_HPP
