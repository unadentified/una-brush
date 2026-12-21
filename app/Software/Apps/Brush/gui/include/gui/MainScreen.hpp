/**
 ******************************************************************************
 * @file    MainScreen.hpp
 * @brief   The four faces: Timer, Today, Week, Menu.
 *
 * One screen object holds every face's widgets and shows the one the model
 * names. Nothing is created or destroyed on a face change: LVGL objects are
 * static storage on the watch, and a face walk has to be free of allocation.
 *
 * The screen is a pure view. It reads the model's last snapshot and never asks
 * the service anything except the export request and the two button actions the
 * model sends - so the ring on the Timer face can never disagree with the
 * countdown beside it.
 *
 * STATUS IS NEVER COLOUR ALONE. A finished half-day is a check mark, an
 * unfinished one a hollow ring, a day still to come a dash: three shapes, so the
 * faces survive a 64-colour panel, a sleeve, and a colour-blind wearer.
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
    void buildMenu();
    void buildHold();

    void drawPager();
    void drawTimer();
    void drawToday();
    void drawWeek();
    void drawMenu();
    void drawHold();

    /// LOG_INFO the face's drawn state, but only when the line changed: a
    /// running session redraws four times a second and the log is the test
    /// surface, so an unchanged line must not be repeated.
    void logLine(const char* line);

    void buildTutorial();
    void showTutorial(bool show);
    void drawTutorial();

    void showTimer(bool show);
    void showToday(bool show);
    void showWeek(bool show);
    void showMenu(bool show);

    Model&    mModel;
    lv_obj_t* mRoot;

    // --- The pager ----------------------------------------------------------
    lv_obj_t* mPager[4];    ///< one dot per face; the one in view is the accent
    lv_obj_t* mChevronUp;   ///< L1, toward the previous face
    lv_obj_t* mChevronDown; ///< L2, toward the next

    // --- The dial, behind everything else on the Timer face -----------------
    lv_obj_t* mDialPlate;      ///< r95 navy plate: the recess the dial sits in
    lv_obj_t* mDialFace;       ///< r86 black face inside the plate
    lv_obj_t* mTick[12];       ///< the twelve graduations on the plate

    // --- Timer face ---------------------------------------------------------
    lv_obj_t* mRingTrack[4];   ///< the dim quadrant track, one per 30 s zone
    lv_obj_t* mRingFill[4];    ///< finished / in-progress quadrant
    lv_obj_t* mQuadrantName;   ///< the zone being brushed, "Ready", "Done"
    lv_obj_t* mCountdown;      ///< M:SS, the biggest thing on the glass
    lv_obj_t* mDoneStreak;     ///< "3-day streak", shown only on Done
    lv_obj_t* mDoneCheck;      ///< the green check beside it
    lv_obj_t* mActionArc;      ///< the amber arc, centred on the SELECT bearing
    lv_obj_t* mZoneBanner;     ///< the inverted banner at a zone change
    lv_obj_t* mZoneBannerText; ///< the zone name, black on cyan

    // --- Today face ---------------------------------------------------------
    lv_obj_t* mTodayTitle;
    lv_obj_t* mRowPlate[2];    ///< the two row plates, navy on black
    lv_obj_t* mMorningLabel;
    lv_obj_t* mEveningLabel;
    lv_obj_t* mMorningDone;    ///< check mark: brushed
    lv_obj_t* mMorningOpen;    ///< hollow ring: not brushed
    lv_obj_t* mEveningDone;
    lv_obj_t* mEveningOpen;
    lv_obj_t* mStreak;
    lv_obj_t* mTodayState;     ///< "Last brush: 20:30" / "No brushes yet"

    // --- Week face ----------------------------------------------------------
    lv_obj_t* mWeekTitle;
    lv_obj_t* mWeekHeaderAm;   ///< "AM" over the morning column
    lv_obj_t* mWeekHeaderPm;   ///< "PM" over the evening column
    lv_obj_t* mWeekInitial[7]; ///< the weekday of each of the last seven days
    lv_obj_t* mWeekDone[2][7];  ///< filled dot: brushed
    lv_obj_t* mWeekOpen[2][7];  ///< hollow ring: missed
    lv_obj_t* mWeekAhead[2][7]; ///< dash: still to come

    // --- Menu face ----------------------------------------------------------
    lv_obj_t* mMenuTitle;
    lv_obj_t* mMenuRow;        ///< "Export sessions"
    lv_obj_t* mMenuDest;       ///< "4 sessions -> USB"
    lv_obj_t* mMenuHint;       ///< "SELECT exports"

    // First run: two pages, built once and filled per page. They are the only
    // thing on the glass until the wearer has read them, which is the one place
    // the app can say how it is left again.
    lv_obj_t* mTutTitle;       ///< "Brush" / "Leaving"
    lv_obj_t* mTutLine[3];     ///< the three lines of the page
    lv_obj_t* mTutHint;        ///< "SELECT: next" / "SELECT: start"

    // --- The exit hold ring --------------------------------------------------
    // On the same centre line and stroke as the Timer ring (r100, w6), so its
    // inner edge is 97 and it never covers text. Created last from the ctor so
    // LVGL stacks it above every face and the tutorial; hidden whenever BACK
    // is up, which is every frame but the one that leaves the app.
    lv_obj_t* mHoldTrack;      ///< the full dim track: the hold has begun
    lv_obj_t* mHoldFill;       ///< amber span: how much of the hold is done

    char     mLastLog[80];   ///< the last line logged, so a redraw can stay quiet
    uint8_t  mLastZone;      ///< the zone the last redraw saw
    uint32_t mBannerUntil;   ///< the inverted banner's expiry, on the kernel clock
};

#endif  // GUI_MAINSCREEN_HPP
