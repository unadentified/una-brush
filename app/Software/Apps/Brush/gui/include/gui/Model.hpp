/**
 ******************************************************************************
 * @file    Model.hpp
 * @brief   GUI-side state: the link to the service process and to the screen.
 *
 * The model holds the last snapshot the service pushed, forwards it to the
 * screen, and turns the four button codes into the actions this card's control
 * map has. It also owns which face is in view: the face is a property of what
 * the wearer is looking at, not of the timer, so the service neither knows nor
 * needs to know which one is on the glass - and the session keeps running while
 * another face is shown.
 *
 * CONTROL MAP (product decision, implemented here and nowhere else):
 *   SELECT (R1) short on the Timer face start / pause / resume / clear a finished
 *                     session (the service's onTap does the four), and on the
 *                     Menu face run the export (its own message). On Today and
 *                     Week it does nothing: those faces show no action to press.
 *   BACK (R2) short   stop: end the session while Prep, Running or Paused. With
 *                     no session on the clock it does nothing - a stray press
 *                     must not close the app
 *   R2 held >= 600 ms exit the app
 *   L1                previous face   L2  next face, over Timer, Today, Week,
 *                     Menu, wrapping
 *
 * SELECT and BACK are the words moulded beside the right-hand buttons, which is
 * why the face's hints name them and not R1/R2.
 *
 * BUTTON TIMING, and the bug this file was rewritten to fix: the kernel sends
 * press -> click -> release for one physical press. A screen that acts on both
 * the click code and the release code therefore fires twice, and the session
 * started and was paused again inside the same press. So a click that arrives
 * while its own press is still down is swallowed: the release carries the hold
 * duration and is the only edge that acts. A click with no press before it (a
 * synthesised click) is still a short press, which keeps the mapping total.
 *
 * A long press is not a code of its own (Button.hpp): it is measured between
 * the press and the release, and the model owns the timing; the screen draws
 * the ring from exitHoldMs().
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
    /// The four faces, in the order L2 walks them. The value is an index, so
    /// wrapping is arithmetic and the count is the wrap modulus.
    enum class Face : uint8_t
    {
        Timer = 0,
        Today,
        Week,
        Menu,   ///< Export lives behind this, as an action on SELECT
        Count,
    };

    Model();

    /// The screen that receives model events. Exactly one is bound at a time.
    void bind(MainScreen* screen) { mScreen = screen; }

    /// Leave the first-run pages, and tell the service so they never return.
    void finishTutorial();

    /// Exit the application.
    void exitApp();

    /// The first-run pages are showing: 0 and 1 are pages, kNoTutorial is off.
    static constexpr uint8_t kNoTutorial = 255u;
    bool    tutorialVisible() const { return mTutorialPage < 2u; }
    uint8_t tutorialPage() const { return mTutorialPage; }

    /// Longest hold the exit gesture measures. Long enough that a wet hand
    /// cannot make it by accident, short enough to feel like one gesture. A
    /// long press is not a button code (Button.hpp): it is measured here between
    /// press and release, and the screen draws the hold from exitHoldMs().
    static constexpr uint32_t kLongPressMs = 600u;

    /// The exit hold in flight: -1 while BACK is up, otherwise 0..kLongPressMs.
    /// The screen's ring is the only view of it; releasing at kLongPressMs calls
    /// exitApp() and clears the screen with it.
    int32_t exitHoldMs() const { return mExitHoldMs; }

    /// One button code, as the kernel delivers it. See the control map above.
    void keyEvent(uint8_t code);

    /// Ask the service for the current snapshot (on start, resume, screen open).
    void requestState();

    /// Ask the service to write sessions.csv. Sent on entering the Export face,
    /// so the file matches what the wearer is looking at when they ask for it.
    void requestExport();

    const brush::Message::State& state() const { return mState; }
    bool haveState() const { return mHaveState; }

    Face face() const { return mFace; }

    /// Milliseconds on the kernel clock, for the screen's own short-lived cues
    /// (the zone banner). The model does not use it for timer arithmetic: the
    /// service owns every figure the faces print.
    uint32_t nowMs() { return mKernel.sys.getTimeMs(); }

    /// True between entering the Export face and the snapshot that answers the
    /// request: the face's waiting state, so "Exporting..." is never a guess
    /// about a latched result from an earlier visit.
    bool exportPending() const { return mExportPending; }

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
    /// Which button a code belongs to, and which edge of it the code is.
    enum class Edge : uint8_t { Press, Click, Release };
    enum class Key : uint8_t { L1 = 0, L2, R1, R2, Count };

    /// What one button is doing: down since pressMs, or not.
    struct KeyState
    {
        bool     down    = false;
        uint32_t pressMs = 0;
    };

    void tap();
    void longPress();
    static bool decodeKey(uint8_t code, Key& key, Edge& edge);
    void setFace(Face face);
    void prevFace();
    void nextFace();
    void onShortPress(Key key);
    void onLongPress(Key key);

    const SDK::Kernel&        mKernel;      ///< The GUI process's kernel interface
    brush::Message::State     mState;       ///< Copied out of the last STATE message
    bool                      mHaveState;

    Face        mFace;            ///< The face in view
    bool        mExportPending;   ///< an EXPORT_CSV is in flight

    /// Exit-hold progress in ms, -1 when BACK is not down. Held here rather
    /// than derived by the screen: the press/release pair known to keyEvent()
    /// is the one that exits, so the ring and the exit cannot disagree.
    int32_t     mExitHoldMs;

    /// 0..1 while the first-run pages are up, kNoTutorial when they are not.
    uint8_t     mTutorialPage;

    KeyState    mKeys[static_cast<uint8_t>(Key::Count)];
};

#endif  // GUI_MODEL_HPP
