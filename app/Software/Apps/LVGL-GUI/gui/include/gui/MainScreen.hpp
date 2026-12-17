/**
 ******************************************************************************
 * @file    MainScreen.hpp
 * @brief   The four faces: Timer, Today, Week, Export.
 *
 * One screen object holds every face's widgets and shows the one the model
 * names. Nothing is created or destroyed on a face change: LVGL objects are
 * static storage on the watch, and a face walk has to be free of allocation.
 *
 * The screen is a pure view. It reads the model's last snapshot and never asks
 * the service anything except the export request and the two button actions the
 * model sends - so the ring on the Timer face can never disagree with the
 * countdown beside it.
 ******************************************************************************
 */

#ifndef GUI_MAINSCREEN_HPP
#define GUI_MAINSCREEN_HPP

#include <cstdint>

#include "lvgl.h"

#include "gui/Model.hpp"

class MainScreen
{
public:
    explicit MainScreen(Model& model);
    ~MainScreen();

    lv_obj_t* root() const { return mRoot; }

    /// Re-read the model's snapshot and draw whichever face is in view.
    void redraw();

private:
    static void keyEventCb(lv_event_t* e);
    void onKey(uint8_t code);

    void buildPager();
    void buildTimer();
    void buildToday();
    void buildWeek();
    void buildExport();

    void drawPager();
    void drawTimer();
    void drawToday();
    void drawWeek();
    void drawExport();

    /// LOG_INFO the face's drawn state, but only when the line changed: a
    /// running session redraws four times a second and the log is the test
    /// surface, so an unchanged line must not be repeated.
    void logLine(const char* line);

    void showTimer(bool show);
    void showToday(bool show);
    void showWeek(bool show);
    void showExport(bool show);

    Model&    mModel;
    lv_obj_t* mRoot;

    // --- The pager ----------------------------------------------------------
    lv_obj_t* mPager[4];    ///< one dot per face; the one in view is white
    lv_obj_t* mChevronUp;   ///< L1, toward the first face
    lv_obj_t* mChevronDown; ///< L2, toward the next

    // --- The cabinet, the deck ------------------------------------------------
    lv_obj_t* mCabinet;        ///< the sculpted head of the machine
    lv_obj_t* mMarquee[2];     ///< its stepped corner lines
    lv_obj_t* mMarqueeDot[2];  ///< the two lit rivets
    lv_obj_t* mDeckOuter;      ///< the recessed four-key slot
    lv_obj_t* mDeckInner;      ///< the black well inside it
    lv_obj_t* mKeyFace[4];     ///< one key per quadrant
    lv_obj_t* mKeyCheck[4];    ///< a completed quadrant's tick
    lv_obj_t* mKeyArrow[4];    ///< the active quadrant's caret
    lv_obj_t* mKeyDot[4];      ///< an empty quadrant's dead lamp
    lv_obj_t* mDigitsShadow;   ///< the countdown's back face, 8 px low
    lv_obj_t* mDigitsMid;      ///< its middle face, 5 px low: the extrusion
    lv_obj_t* mActionBar[2];   ///< the two bars beside the action word

    // --- Timer face ---------------------------------------------------------
    lv_obj_t* mQuadrantName;   ///< "Upper right", "Ended early", ...
    lv_obj_t* mCountdown;      ///< M:SS, the biggest thing on the glass
    lv_obj_t* mLegend;         ///< the one action that works right now

    // --- Today face ---------------------------------------------------------
    lv_obj_t* mTodayTitle;
    lv_obj_t* mRowPlate[2];    ///< the two row plates, navy on black
    lv_obj_t* mMorningLabel;
    lv_obj_t* mEveningLabel;
    lv_obj_t* mMorningTick;
    lv_obj_t* mEveningTick;
    lv_obj_t* mStreak;
    lv_obj_t* mTodayState;   ///< "Not yet today" / "Last 07:12" / "Yesterday 21:40"

    // --- Week face ----------------------------------------------------------
    lv_obj_t* mWeekTitle;
    lv_obj_t* mWeekInitial[14];
    lv_obj_t* mWeekTick[28];

    // --- Export face --------------------------------------------------------
    lv_obj_t* mExportTitle;
    lv_obj_t* mExportState;

    char mLastLog[80];   ///< the last line logged, so a redraw can stay quiet
};

#endif  // GUI_MAINSCREEN_HPP
