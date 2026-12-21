/**
 ******************************************************************************
 * @file    MainScreen.cpp
 * @brief   The four faces - see MainScreen.hpp.
 *
 * GEOMETRY, and the rule every text block below is placed by. The glass is a
 * circle of radius 108 about (120, 120). For a text block placed at box
 * y = top with height h, the block's distance from the centre is
 *     y = |top + h/2 - 120|
 * and two bounds apply to its measured width:
 *     the visible circle   width <= 2 * sqrt(108^2 - y^2)
 *     the ring's inner edge width <= 2 * sqrt(96^2 - y^2)
 * The second is the one that matters on the Timer face: its ring sits at radius
 * 100 with a 6 px stroke, so its inner edge is 97 and no glyph may reach it.
 *
 * PALETTE. One accent, one plate, black everywhere else. The panel quantises to
 * a 4x4x4 cube, so every colour below is a step of that cube and there are no
 * gradients: depth is one navy step, never a blend.
 *
 * FONTS. Only Montserrat 14 is compiled into LVGL, so the app ships three of
 * its own faces generated from Poppins-Medium.ttf by the SDK's asset generator
 * (assets/assets.json -> the generated .c files in assets/fonts, committed):
 *     brush_time_72  0x30-0x3A  digits and ':' at 72 px - the countdown
 *     brush_18       0x20-0x7E  18 px - headings, the zone name, the streak
 *     brush_14       0x20-0x7E  14 px - secondary text, hints, the week grid
 * There is no 20 px face: the brief's 20 px minimum for secondary text is met by
 * brush_18 where the band allows it and by brush_14 where it does not.
 ******************************************************************************
 */

#include "gui/MainScreen.hpp"

#include <cstdio>
#include <cstring>

#include "SDK/GUI/Color.hpp"
#include "SDK/GUI/LVGL/Draw.hpp"

#include "BrushTimer.hpp"

#define LOG_MODULE_PRX      "MainScreen"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

namespace Draw = SDK::LVGL::Draw;
namespace Col  = SDK::GUI::Color;

// The generated faces (assets/fonts/*.c, built by the SDK's lvgl_assets.py).
extern const lv_font_t brush_time_72;
extern const lv_font_t brush_18;
extern const lv_font_t brush_14;

namespace
{
// --- The glass -------------------------------------------------------------
constexpr int32_t kCx = 120;
constexpr int32_t kCy = 120;

// --- The Timer ring --------------------------------------------------------
/// Centre-line radius of the ring and its stroke width. The stroke's inner edge
/// is at 100 - 3 = 97, which is why every text bound below uses radius 96.
constexpr int32_t kRingRadius = 100;
constexpr int32_t kRingWidth  = 6;

/// The action arc's own centre line: just outside the ring, so the amber never
/// covers a degree of progress. Inner edge 103.5, outer 106.5, glass at 108.
constexpr int32_t kActionRadius = 105;
constexpr int32_t kActionWidth  = 3;

/// Where the case moulds its right-hand words, measured off the simulator's own
/// housing skin (`Utilities/Simulator/Skins/landscape_black.png`, 379x520, screen
/// centre at 189.5, 266.5, bright pixels binned in three degrees): `SELECT`'s ink
/// runs 48..69 degrees clockwise of twelve and `BACK`'s 108..129. The amber arc
/// used to span 0..44, which is empty glass between twelve and one o'clock and
/// stops four degrees short of the word it is meant to mark. It is now centred on
/// `SELECT`'s mid-bearing, so the colour points at the button it belongs to.
constexpr int32_t kSelectBearing = 59;    ///< 0 = twelve o'clock, clockwise
constexpr int32_t kActionSweep   = 44;    ///< the arc's angular width, unchanged
constexpr int32_t kActionStart   = kSelectBearing - kActionSweep / 2;    ///< 37
constexpr int32_t kActionEnd     = kSelectBearing + kActionSweep / 2;    ///< 81

/// The arc each 30 s zone owns, in degrees (0 = 12 o'clock, clockwise).
/// Upper left, upper right, lower left, lower right - the brief's q0..q3, whose
/// order is not the ring's clockwise order past q1.
constexpr int32_t kArcStart[4] = {270, 0, 180, 90};

// --- The palette -----------------------------------------------------------
/// One accent (ink), one secondary step of the same hue (mist), one plate navy,
/// and the panel's own top grey for text. Nothing else: a second hue is what
/// made the old screens disagree with each other.
constexpr uint32_t kDialNavy = 0x000040;   ///< plate behind the dial
constexpr uint32_t kDialEdge = 0x004040;   ///< the spent ring, the plate's rim
constexpr uint32_t kInk      = 0x00C0C0;   ///< live: finished zones, marks
constexpr uint32_t kMist     = 0x80C0C0;   ///< secondary ink: names, hints
constexpr uint32_t kOpen     = 0x808080;   ///< grey: an unfinished mark
/// Amber is the ACTION and nothing else: the arc over SELECT and the exit
/// hold ring draw exactly what the held button does, so the colour never means
/// "good" or "live", only "pressing".
constexpr uint32_t kAmber    = 0xC08000;   ///< C0 80 00, 6.3:1 on black
constexpr uint32_t kDone     = 0x00C000;   ///< the check at the end, 8.5:1

/// Twelve graduations, every 30 degrees, in the 5 px between the dial face (r86)
/// and the plate's edge (r91). {x1, y1, x2, y2}, absolute on the glass.
constexpr int16_t kTickSeg[12][4] = {
    {120, 34, 120, 29}, {163, 46, 166, 41}, {194, 77, 199, 74}, {206, 120, 211, 120},
    {194, 163, 199, 165}, {163, 194, 166, 199}, {120, 206, 120, 211}, {77, 194, 74, 199},
    {46, 163, 41, 166}, {34, 120, 29, 120}, {46, 77, 41, 74}, {77, 46, 74, 41}};

// --- The face pager --------------------------------------------------------
/// Four dots across the top say how many faces there are and which one is in
/// view; a chevron each side says the left-hand buttons move between them.
/// At y = 34 the dots' ink spans x 99..141 (r 88.5) and each chevron x 82..158
/// (r 91.8), inside radius 96; check-circles.py is the authority.
constexpr int32_t kPagerY       = 34;
constexpr int32_t kPagerPitch   = 14;
constexpr int32_t kPagerDotR    = 3;
constexpr int32_t kChevronUpX   = 88;
constexpr int32_t kChevronDownX = 152;

// --- Timer face bands ------------------------------------------------------
/// Zone name: box y 50..72, h 22 (brush_18), band y = 59.
///   width <= 2*sqrt(108^2-59^2) = 180.9, <= 2*sqrt(96^2-59^2) = 151.5
///   widest "Upper right" = 93.7 measured, "Ended early" = 106.3
constexpr int32_t kNameY = 44;
constexpr int32_t kNameX = 20;
constexpr int32_t kNameW = 200;

/// Countdown: brush_time_72's line height is 54, so the box is y 93..147 and the
/// block is centred on the glass. "2:00" measures 146.8 px of ink, 19 px inside
/// the ring's inner edge.
constexpr int32_t kCountX = 20;
constexpr int32_t kCountW = 200;

/// The state line under the digits (brush_14, h 19): box y 150..169, band y 49.
///   <= 2*sqrt(96^2-49^2) = 165 wide; "12-day streak" = 86, "PAUSED" = 48.
constexpr int32_t kStateLineY = 150;

// --- Today face bands ------------------------------------------------------
/// Measured from the simulator's own render (check-circles.py's ink rows).
/// Title "Today": box y 52..74, band y = 55; "Today" = 57.0 wide.
constexpr int32_t kTodayTitleY = 52;

/// Morning / Evening rows: box h 22, pitch 32 from y = 84, right-aligned so the
/// two words end on one edge with the mark beyond it.
///   morning band y = 24: <= 186.2 wide; "Morning" = 72.4
///   evening band y = 8:  <= 191.2 wide; "Evening" = 53.8
constexpr int32_t kRowX     = 40;
constexpr int32_t kRowW     = 100;
constexpr int32_t kMorningY = 84;
constexpr int32_t kEveningY = 116;

/// The marks: a 16 px check or a 9 px ring, centred at x 158.
///   at y 96 (band 24) the outer edge is x 166, well inside 186;
///   at y 128 (band 8) it is inside 191.
constexpr int32_t kMarkCx        = 158;
constexpr int32_t kMorningMarkCy = 96;
constexpr int32_t kEveningMarkCy = 128;

/// Streak: box y 148..170, band y = 38; "365-day streak" = 96 wide, <= 175.9.
constexpr int32_t kStreakY = 148;

/// The state line (brush_14, h 19): box y 172..191, band y 61..63.
///   <= 144.0 wide at the widest band; "Yesterday 20:30" = 96, "No brushes yet" = 92.
constexpr int32_t kTodayStateY = 172;

// --- Week face bands -------------------------------------------------------
/// Title "Week": box y 36..58, band y 73; "Week" = 50.3 wide, <= 124.7.
constexpr int32_t kWeekTitleY = 36;

/// AM / PM column headers (brush_14, h 19): box y 58..77, band y 52.5.
///   <= 2*sqrt(96^2-52.5^2) = 160.8 wide; "AM" = 20, the pair spans x 112..168.
constexpr int32_t kWeekHeaderY = 58;
constexpr int32_t kWeekAmCx    = 122;
constexpr int32_t kWeekPmCx    = 158;

/// Seven rows, pitch 18 from y 76: the last row's box ends at 200 (band 80,
/// half-width 53 -> x 67..173), so the day initial sits at x 70 and the evening
/// column's marks end at 161. Both inside, with 12 px to spare.
constexpr int32_t kWeekGridY = 76;
constexpr int32_t kWeekPitch = 18;
constexpr int32_t kWeekInitX = 70;
constexpr int32_t kWeekInitW = 16;
constexpr int32_t kWeekMarkR = 3;

constexpr char kWeekdayInitial[7] = {'M', 'T', 'W', 'T', 'F', 'S', 'S'};

// --- Menu face bands -------------------------------------------------------
/// Title "Menu": box y 64..86, band y 34; "Menu" = 50 wide, <= 186.
constexpr int32_t kMenuTitleY = 64;
/// Row: brush_18, box y 100..122, band y 9; "Export sessions" = 132 wide, <= 191.
constexpr int32_t kMenuRowY = 100;
/// Destination: brush_14, box y 126..145, band y 25; "400 sessions -> USB" = 134, <= 186.
constexpr int32_t kMenuDestY = 126;
/// Hint: brush_14, box y 160..179, band y 59; "SELECT exports" = 96, <= 135.
constexpr int32_t kMenuHintY = 160;

/**
 * The four zone names, one per index. Duplicated from
 * brush::BrushTimer::quadrantName deliberately: that function is compiled into
 * the *service* (and into the host tests) from Libs/Sources/BrushTimer.cpp, and
 * the arm GUI target links no Libs objects - calling it from here would fail the
 * arm link with "undefined reference to brush::BrushTimer::quadrantName" while
 * still passing on the host simulator. BrushTimer.hpp is the source of truth.
 */
constexpr const char* kQuadrantName[4] = {"Upper left", "Upper right", "Lower left", "Lower right"};

/// "M:SS" from a millisecond count, rounded up: a countdown that truncates
/// shows 1:59 for three quarters of the first second.
void formatClock(char* buf, std::size_t n, uint32_t ms)
{
    const uint32_t sec = (ms + 999u) / 1000u;
    std::snprintf(buf, n, "%u:%02u", static_cast<unsigned>(sec / 60u),
                  static_cast<unsigned>(sec % 60u));
}

/// "M:SS" from an elapsed count, rounded down: the wearer has brushed that many
/// whole seconds and no more.
void formatElapsed(char* buf, std::size_t n, uint32_t ms)
{
    const uint32_t sec = ms / 1000u;
    std::snprintf(buf, n, "%u:%02u", static_cast<unsigned>(sec / 60u),
                  static_cast<unsigned>(sec % 60u));
}

/// Set a label's text only when it differs: LVGL re-lays-out on every set, and
/// a running session redraws four times a second.
void setText(lv_obj_t* lbl, const char* text)
{
    const char* cur = lv_label_get_text(lbl);
    if (cur == nullptr || std::strcmp(cur, text) != 0)
    {
        lv_label_set_text(lbl, text);
    }
}

void setTextColor(lv_obj_t* lbl, uint32_t color)
{
    const lv_color_t cur = lv_obj_get_style_text_color(lbl, LV_PART_MAIN);
    if (!lv_color_eq(cur, Draw::rgb(color)))
    {
        lv_obj_set_style_text_color(lbl, Draw::rgb(color), LV_PART_MAIN);
    }
}

void setBgColor(lv_obj_t* obj, uint32_t color)
{
    const lv_color_t cur = lv_obj_get_style_bg_color(obj, LV_PART_MAIN);
    if (!lv_color_eq(cur, Draw::rgb(color)))
    {
        lv_obj_set_style_bg_color(obj, Draw::rgb(color), LV_PART_MAIN);
    }
}

/// An arc's colour is its own style property, not the background's.
void setRingColor(lv_obj_t* arcObj, uint32_t color)
{
    const lv_color_t cur = lv_obj_get_style_arc_color(arcObj, LV_PART_MAIN);
    if (!lv_color_eq(cur, Draw::rgb(color)))
    {
        Draw::setArcColor(arcObj, color);
    }
}

/// Aim an arc at a zone, or at the part of it that is done. A zero-length span
/// is hidden rather than drawn: lv_arc draws nothing for it, but "nothing" still
/// costs an invalidated object four times a second.
void setSpan(lv_obj_t* arcObj, int32_t startDeg, int32_t endDeg)
{
    if (endDeg <= startDeg)
    {
        Draw::setHidden(arcObj, true);
        return;
    }
    Draw::setHidden(arcObj, false);
    Draw::setArc(arcObj, startDeg, endDeg);
}

/// A two-segment chevron, drawn as an lv_line because the generated fonts hold
/// ASCII only and the arrow has to be a shape.
lv_obj_t* chevron(lv_obj_t* parent, int32_t cx, int32_t cy, bool up)
{
    static lv_point_precise_t upPts[3]   = {{0, 6}, {6, 0}, {12, 6}};   // ^
    static lv_point_precise_t downPts[3] = {{0, 0}, {6, 6}, {12, 0}};   // v

    lv_obj_t* lineObj = lv_line_create(parent);
    lv_line_set_points(lineObj, up ? upPts : downPts, 3);
    lv_obj_set_style_line_width(lineObj, 2, LV_PART_MAIN);
    lv_obj_set_style_line_color(lineObj, Draw::rgb(Col::GRAY), LV_PART_MAIN);
    lv_obj_set_pos(lineObj, cx - 6, cy - 3);
    return lineObj;
}

/// A check mark: the "done" shape. One lv_line with two strokes, so it is a
/// shape rather than a glyph the font may not carry.
lv_obj_t* checkMark(lv_obj_t* parent, int32_t x, int32_t y, uint32_t color = kInk)
{
    static lv_point_precise_t pts[3] = {{0, 7}, {5, 13}, {14, 0}};

    lv_obj_t* lineObj = lv_line_create(parent);
    lv_line_set_points(lineObj, pts, 3);
    lv_obj_set_style_line_width(lineObj, 3, LV_PART_MAIN);
    lv_obj_set_style_line_color(lineObj, Draw::rgb(color), LV_PART_MAIN);
    lv_obj_set_pos(lineObj, x, y);
    return lineObj;
}

/// A short vertical dash: the "still to come" shape, deliberately unlike both
/// the filled dot (done) and the ring (missed).
lv_obj_t* dashMark(lv_obj_t* parent, int32_t cx, int32_t cy)
{
    static lv_point_precise_t pts[2] = {{0, 0}, {0, 7}};

    lv_obj_t* lineObj = lv_line_create(parent);
    lv_line_set_points(lineObj, pts, 2);
    lv_obj_set_style_line_width(lineObj, 2, LV_PART_MAIN);
    lv_obj_set_style_line_color(lineObj, Draw::rgb(kOpen), LV_PART_MAIN);
    lv_obj_set_pos(lineObj, cx, cy - 3);
    return lineObj;
}

}  // namespace

MainScreen::MainScreen(Model& model)
    : mModel(model)
    , mRoot(nullptr)
    , mLastLog{0}
    , mLastZone(0xFFu)
    , mBannerUntil(0u)
{
    mRoot = lv_obj_create(nullptr);
    Draw::applyScreen(mRoot);   // black to start with
    lv_obj_add_event_cb(mRoot, &MainScreen::keyEventCb, LV_EVENT_KEY, this);

    // Timer first: its dial is a 190 px plate, and LVGL stacks in creation order,
    // so the pager has to be created after it to stay on top of it.
    buildTimer();
    buildPager();
    buildToday();
    buildWeek();
    buildMenu();
    // Last, so it is above every face and the first-run pages: a hold has to
    // be visible wherever the wearer happens to be when they leave.
    buildHold();

    mModel.bind(this);
    redraw();
}

MainScreen::~MainScreen()
{
    mModel.bind(nullptr);
    lv_obj_delete(mRoot);
}

void MainScreen::keyEventCb(lv_event_t* e)
{
    auto* self = static_cast<MainScreen*>(lv_event_get_user_data(e));
    self->onKey(static_cast<uint8_t>(lv_event_get_key(e)));
}

void MainScreen::onKey(uint8_t code)
{
    // The model owns the press/release timing, the control map and the face in
    // view; the screen only forwards what the kernel delivered.
    mModel.keyEvent(code);
}

// --- Construction ----------------------------------------------------------

void MainScreen::buildPager()
{
    // Centred: four dots on a 14 px pitch span 42 px, i.e. x 99..141.
    const int32_t x0 = kCx - (3 * kPagerPitch) / 2;
    for (uint8_t k = 0; k < 4; ++k)
    {
        // The inactive dots are kOpen, not GRAY_DARK: a dot that says "not this
        // face" is information, and 40 40 40 on black measures 2.0:1.
        mPager[k] = Draw::dot(mRoot, x0 + k * kPagerPitch, kPagerY, kPagerDotR,
                              (k == 0) ? kInk : kOpen);
    }

    mChevronUp   = chevron(mRoot, kChevronUpX, kPagerY, true);
    mChevronDown = chevron(mRoot, kChevronDownX, kPagerY, false);
}

void MainScreen::buildTimer()
{
    // The dial is built first so it is behind the ring: a navy plate with a
    // black face sunk into it, and a graduation every 30 degrees on the rim.
    mDialPlate = Draw::box(mRoot, kCx - 95, kCy - 95, 190, 190, kDialNavy,
                           LV_RADIUS_CIRCLE);
    mDialFace  = Draw::box(mRoot, kCx - 86, kCy - 86, 172, 172, Col::BLACK,
                           LV_RADIUS_CIRCLE);

    // lv_line keeps the pointer it is given, so the points live as long as the
    // screen does; twelve segments are all this face will ever need.
    static lv_point_precise_t tickPts[12][2];
    for (uint8_t i = 0; i < 12; ++i)
    {
        tickPts[i][0] = {kTickSeg[i][0], kTickSeg[i][1]};
        tickPts[i][1] = {kTickSeg[i][2], kTickSeg[i][3]};
        mTick[i] = lv_line_create(mRoot);
        lv_line_set_points(mTick[i], tickPts[i], 2);
        lv_obj_set_style_line_width(mTick[i], 2, LV_PART_MAIN);
        lv_obj_set_style_line_color(mTick[i], Draw::rgb(kDialEdge), LV_PART_MAIN);
        lv_obj_set_pos(mTick[i], 0, 0);
    }

    // THE RING MEASURES THE TWO MINUTES, in four 30 s segments: one segment per
    // zone of the mouth. A finished zone is a full segment in the accent, the
    // zone being brushed fills as its 30 s pass, and the zones still to come sit
    // on the dim track. It is not a countdown dial - the countdown is the digits.
    for (uint8_t k = 0; k < 4; ++k)
    {
        mRingTrack[k] = Draw::arc(mRoot, kCx, kCy, kRingRadius, kRingWidth,
                                  kArcStart[k], kArcStart[k] + 90, kDialEdge, false);
    }
    // The fills sit on top of the track, rounded so the growing end reads as a
    // leading edge rather than a cut.
    for (uint8_t k = 0; k < 4; ++k)
    {
        mRingFill[k] = Draw::arc(mRoot, kCx, kCy, kRingRadius, kRingWidth,
                                 kArcStart[k], kArcStart[k] + 90, kInk, true);
    }

    mQuadrantName = Draw::label(mRoot, &brush_18, "Brush", kNameX, kNameY, kNameW,
                                LV_TEXT_ALIGN_CENTER, kMist);

    const int32_t countH = lv_font_get_line_height(&brush_time_72);

    // Flat, bold and undecorated: the three-label extrusion this face used to
    // carry fringed the digits with teal on a 64-colour panel, which reads as a
    // rendering fault rather than as depth.
    mCountdown = Draw::label(mRoot, &brush_time_72, "2:00", kCountX, kCy - countH / 2,
                             kCountW, LV_TEXT_ALIGN_CENTER, Col::WHITE);

    mDoneStreak = Draw::label(mRoot, &brush_14, "", 20, kStateLineY, 200,
                              LV_TEXT_ALIGN_CENTER, kMist);

    // The amber arc sits just outside the ring, centred on the SELECT bearing,
    // and marks the button rather than naming it. It used to sit on the ring,
    // where 44 deg of amber hid the current zone's growth, and then spanned
    // 0..44 deg, which is glass above one o'clock and not the button at all.
    // Amber is the action colour and only the action.
    mActionArc = Draw::arc(mRoot, kCx, kCy, kActionRadius, kActionWidth,
                           kActionStart, kActionEnd, kAmber, true);

    // The zone change banner: the name inverted, black on cyan, for 1.5 s. It is
    // built here and hidden; drawTimer shows it when the zone has just moved.
    mZoneBanner     = Draw::box(mRoot, 64, 42, 112, 26, kInk, 6);
    mZoneBannerText = Draw::label(mRoot, &brush_18, "", 64, 42, 112,
                                  LV_TEXT_ALIGN_CENTER, Col::BLACK);

    mDoneCheck = checkMark(mRoot, 52, kStateLineY - 2, kDone);

    buildTutorial();
}

void MainScreen::buildTutorial()
{
    // Two pages, centred in the r96 text-safe circle. The words are the whole
    // point: the app's keys are not printed anywhere else on a first run, and
    // the way out - a hold on BACK - is the one thing a wearer cannot guess.
    mTutTitle = Draw::label(mRoot, &brush_18, "Brush", 20, 52, 200,
                            LV_TEXT_ALIGN_CENTER, kInk);
    for (uint8_t i = 0; i < 3; ++i)
    {
        mTutLine[i] = Draw::label(mRoot, &brush_14, "", 20, 96 + 26 * i, 200,
                                  LV_TEXT_ALIGN_CENTER, kMist);
    }
    mTutHint = Draw::label(mRoot, &brush_14, "SELECT: next", 20, 176, 200,
                           LV_TEXT_ALIGN_CENTER, kAmber);
}

void MainScreen::buildToday()
{
    // Two navy plates give the rows a surface to sit on; they are decorative, so
    // an untouched half-day is a hollow ring on the same plate, not a missing row.
    mRowPlate[0] = Draw::box(mRoot, 45, 82, 150, 28, kDialNavy, 8);
    mRowPlate[1] = Draw::box(mRoot, 45, 114, 150, 28, kDialNavy, 8);

    mTodayTitle = Draw::label(mRoot, &brush_18, "Today", 20, kTodayTitleY, 200,
                              LV_TEXT_ALIGN_CENTER, kInk);

    mMorningLabel = Draw::label(mRoot, &brush_18, "Morning", kRowX, kMorningY, kRowW,
                                LV_TEXT_ALIGN_RIGHT, Col::WHITE);
    mEveningLabel = Draw::label(mRoot, &brush_18, "Evening", kRowX, kEveningY, kRowW,
                                LV_TEXT_ALIGN_RIGHT, Col::WHITE);

    // Two shapes per row, one shown at a time: a check when the half-day is
    // brushed, a hollow ring when it is not. Shape, not hue.
    mMorningDone = checkMark(mRoot, kMarkCx - 7, kMorningMarkCy - 7);
    mMorningOpen = Draw::arc(mRoot, kMarkCx, kMorningMarkCy, 5, 2, 0, 360, kOpen, false);
    mEveningDone = checkMark(mRoot, kMarkCx - 7, kEveningMarkCy - 7);
    mEveningOpen = Draw::arc(mRoot, kMarkCx, kEveningMarkCy, 5, 2, 0, 360, kOpen, false);

    mStreak = Draw::label(mRoot, &brush_18, "0-day streak", 20, kStreakY, 200,
                          LV_TEXT_ALIGN_CENTER, kInk);

    mTodayState = Draw::label(mRoot, &brush_14, "No brushes yet", 20, kTodayStateY, 200,
                              LV_TEXT_ALIGN_CENTER, Col::GRAY);
}

void MainScreen::buildWeek()
{
    mWeekTitle = Draw::label(mRoot, &brush_18, "Week", 20, kWeekTitleY, 200,
                             LV_TEXT_ALIGN_CENTER, kInk);

    mWeekHeaderAm = Draw::label(mRoot, &brush_14, "AM", kWeekAmCx - 10, kWeekHeaderY,
                                20, LV_TEXT_ALIGN_CENTER, kMist);
    mWeekHeaderPm = Draw::label(mRoot, &brush_14, "PM", kWeekPmCx - 10, kWeekHeaderY,
                                20, LV_TEXT_ALIGN_CENTER, kMist);

    for (uint8_t i = 0; i < 7; ++i)
    {
        const int32_t y = kWeekGridY + kWeekPitch * i;
        mWeekInitial[i] = Draw::label(mRoot, &brush_14, "M", kWeekInitX, y, kWeekInitW,
                                      LV_TEXT_ALIGN_CENTER, Col::WHITE);

        const int32_t cy = y + 9;
        for (uint8_t col = 0; col < 2; ++col)
        {
            const int32_t cx = (col == 0) ? kWeekAmCx : kWeekPmCx;
            mWeekDone[col][i]  = Draw::dot(mRoot, cx, cy, kWeekMarkR, kInk);
            mWeekOpen[col][i]  = Draw::arc(mRoot, cx, cy, 4, 2, 0, 360, kOpen, false);
            mWeekAhead[col][i] = dashMark(mRoot, cx, cy);
        }
    }
}

void MainScreen::buildMenu()
{
    // Export is an action, not a face: it lives one level in, behind an explicit
    // SELECT, and it says where the file goes. The ring is for what the wearer
    // reads; a file write is not one of those things.
    mMenuTitle = Draw::label(mRoot, &brush_18, "Menu", 20, kMenuTitleY, 200,
                             LV_TEXT_ALIGN_CENTER, kInk);
    mMenuRow   = Draw::label(mRoot, &brush_18, "Export sessions", 20, kMenuRowY, 200,
                             LV_TEXT_ALIGN_CENTER, Col::WHITE);
    mMenuDest  = Draw::label(mRoot, &brush_14, "sessions.csv -> USB", 20, kMenuDestY, 200,
                             LV_TEXT_ALIGN_CENTER, kMist);
    mMenuHint  = Draw::label(mRoot, &brush_14, "SELECT exports", 20, kMenuHintY, 200,
                             LV_TEXT_ALIGN_CENTER, kMist);
}

void MainScreen::buildHold()
{
    // The exit hold ring, the workout app's hold indicator re-expressed as an
    // lv_arc. Same centre line and stroke as the Timer ring (r100, w6): the
    // 97..103 band is the one place on the glass where a ring costs no text,
    // and the hold can start on any face. Hidden at build: BACK being up is
    // the ordinary state, and a dim circle is not part of any face.
    mHoldTrack = Draw::arc(mRoot, kCx, kCy, kRingRadius, kRingWidth, 0, 360,
                           kDialEdge, false);
    mHoldFill  = Draw::arc(mRoot, kCx, kCy, kRingRadius, kRingWidth, 0, 0,
                           kAmber, true);
    Draw::setHidden(mHoldTrack, true);
    Draw::setHidden(mHoldFill, true);
}

// --- Visibility ------------------------------------------------------------

void MainScreen::showTutorial(bool show)
{
    const bool hide = !show;
    Draw::setHidden(mTutTitle, hide);
    for (uint8_t i = 0; i < 3; ++i)
    {
        Draw::setHidden(mTutLine[i], hide);
    }
    Draw::setHidden(mTutHint, hide);
}

void MainScreen::drawTutorial()
{
    static const char* const kTitles[2] = {"Brush", "Buttons"};
    static const char* const kLines[2][3] = {
        {"Two minutes", "Four zones", "A buzz at each change"},
        {"SELECT starts on Timer", "BACK ends, hold exits", "Left keys: change face"},
    };
    static const char* const kHints[2] = {"SELECT: next", "SELECT: done"};

    const uint8_t page = (mModel.tutorialPage() < 2u) ? mModel.tutorialPage() : 1u;
    setText(mTutTitle, kTitles[page]);
    for (uint8_t i = 0; i < 3; ++i)
    {
        setText(mTutLine[i], kLines[page][i]);
    }
    setText(mTutHint, kHints[page]);
}

void MainScreen::showTimer(bool show)
{
    const bool hide = !show;
    for (uint8_t k = 0; k < 4; ++k)
    {
        Draw::setHidden(mRingTrack[k], hide);
        Draw::setHidden(mRingFill[k], hide);
    }
    Draw::setHidden(mDialPlate, hide);
    Draw::setHidden(mDialFace, hide);
    for (uint8_t i = 0; i < 12; ++i)
    {
        Draw::setHidden(mTick[i], hide);
    }
    Draw::setHidden(mQuadrantName, hide);
    Draw::setHidden(mCountdown, hide);
    Draw::setHidden(mDoneStreak, hide);
    Draw::setHidden(mDoneCheck, hide);
    Draw::setHidden(mActionArc, hide);
    Draw::setHidden(mZoneBanner, hide);
    Draw::setHidden(mZoneBannerText, hide);
}

void MainScreen::showToday(bool show)
{
    const bool hide = !show;
    Draw::setHidden(mTodayTitle, hide);
    Draw::setHidden(mMorningLabel, hide);
    Draw::setHidden(mEveningLabel, hide);
    Draw::setHidden(mMorningDone, hide);
    Draw::setHidden(mMorningOpen, hide);
    Draw::setHidden(mEveningDone, hide);
    Draw::setHidden(mEveningOpen, hide);
    Draw::setHidden(mStreak, hide);
    Draw::setHidden(mTodayState, hide);
    Draw::setHidden(mRowPlate[0], hide);
    Draw::setHidden(mRowPlate[1], hide);
}

void MainScreen::showWeek(bool show)
{
    const bool hide = !show;
    Draw::setHidden(mWeekTitle, hide);
    Draw::setHidden(mWeekHeaderAm, hide);
    Draw::setHidden(mWeekHeaderPm, hide);
    for (uint8_t i = 0; i < 7; ++i)
    {
        Draw::setHidden(mWeekInitial[i], hide);
        for (uint8_t col = 0; col < 2; ++col)
        {
            Draw::setHidden(mWeekDone[col][i], hide);
            Draw::setHidden(mWeekOpen[col][i], hide);
            Draw::setHidden(mWeekAhead[col][i], hide);
        }
    }
}

void MainScreen::showMenu(bool show)
{
    const bool hide = !show;
    Draw::setHidden(mMenuTitle, hide);
    Draw::setHidden(mMenuRow, hide);
    Draw::setHidden(mMenuDest, hide);
    Draw::setHidden(mMenuHint, hide);
}

// --- Drawing ---------------------------------------------------------------

void MainScreen::redraw()
{
    const Model::Face face = mModel.face();
    const bool tutorial = mModel.tutorialVisible();

    drawPager();

    showTutorial(tutorial);
    if (tutorial)
    {
        // Nothing else on the glass: four faces of widgets behind a first-run
        // page would be a crowd, and the pager would offer faces to swipe to
        // that the pages are about to explain.
        showTimer(false);
        showToday(false);
        showWeek(false);
        showMenu(false);
        drawTutorial();
        drawHold();

        char line[48];
        std::snprintf(line, sizeof line, "face Tutorial page %u",
                      static_cast<unsigned>(mModel.tutorialPage()));
        logLine(line);
        return;
    }

    showTimer(face == Model::Face::Timer);
    showToday(face == Model::Face::Today);
    showWeek(face == Model::Face::Week);
    showMenu(face == Model::Face::Menu);

    switch (face)
    {
        case Model::Face::Timer: drawTimer(); break;
        case Model::Face::Today: drawToday(); break;
        case Model::Face::Week: drawWeek(); break;
        case Model::Face::Menu: drawMenu(); break;
        default: break;
    }

    // Above whichever face was just drawn: BACK is the exit gesture on all of
    // them, so the hold indicator belongs to none of them.
    drawHold();
}

void MainScreen::drawPager()
{
    const brush::Message::State& s = mModel.state();
    const uint8_t st = s.timerState;

    // Hidden while a session is on the glass: during the brush the only things
    // that matter are the zone and the time, and two chevrons beside four dots
    // are four dots too many at arm's length with a wet hand.
    const bool busy = (st == static_cast<uint8_t>(brush::TimerState::Prep)) ||
                      (st == static_cast<uint8_t>(brush::TimerState::Running)) ||
                      (st == static_cast<uint8_t>(brush::TimerState::Paused)) ||
                      mModel.tutorialVisible();

    const uint8_t inView = static_cast<uint8_t>(mModel.face());
    for (uint8_t k = 0; k < 4; ++k)
    {
        setBgColor(mPager[k], (k == inView) ? kInk : kOpen);
        Draw::setHidden(mPager[k], busy);
    }
    Draw::setHidden(mChevronUp, busy);
    Draw::setHidden(mChevronDown, busy);
}

void MainScreen::drawHold()
{
    const int32_t held = mModel.exitHoldMs();
    if (held < 0)
    {
        Draw::setHidden(mHoldTrack, true);
        Draw::setHidden(mHoldFill, true);
        return;
    }

    // A full dim ring is the track, and the amber span grows clockwise from
    // twelve o'clock: the ring is full at kLongPressMs, which is the release
    // that exits. Length and position carry the progress - the colour is only
    // "this is the action", never "nearly there". 10 Hz gives about six steps
    // over the hold, so the span is chunky and that is the glass's limit.
    const int32_t span = static_cast<int32_t>(
        (static_cast<uint32_t>(held) * 360u) / Model::kLongPressMs);
    Draw::setHidden(mHoldTrack, false);
    setSpan(mHoldFill, 0, span);
}

void MainScreen::drawTimer()
{
    const brush::Message::State& s = mModel.state();
    const uint8_t st = s.timerState;

    const bool idle    = (st == static_cast<uint8_t>(brush::TimerState::Idle));
    const bool prep    = (st == static_cast<uint8_t>(brush::TimerState::Prep));
    const bool running = (st == static_cast<uint8_t>(brush::TimerState::Running));
    const bool paused  = (st == static_cast<uint8_t>(brush::TimerState::Paused));
    const bool done    = (st == static_cast<uint8_t>(brush::TimerState::Done));
    const bool live    = running || paused;

    // --- The ring ----------------------------------------------------------
    // Finished zones are full segments in the accent; the zone being brushed
    // fills in proportion to the time spent inside it; the zones still to come
    // stay on the dim track.
    //
    // The ring measures the two minutes of brushing, so it is hidden while
    // `Ready` counts: the clock has not started, and a dim empty dial beside a
    // countdown would read as zero progress at a time nothing is being measured.
    for (uint8_t k = 0; k < 4; ++k)
    {
        const int32_t start = kArcStart[k];
        if (prep)
        {
            Draw::setHidden(mRingTrack[k], true);
            setSpan(mRingFill[k], start, start);
            continue;
        }
        Draw::setHidden(mRingTrack[k], false);

        // The zone being brushed is carried on the track as well as in the name:
        // a step brighter than the rest, so "where am I" needs no reading.
        const bool current = live && (k == s.quadrant) && (k >= s.quadrantsDone);
        setRingColor(mRingTrack[k], current ? kMist : kDialEdge);

        if (k < s.quadrantsDone)
        {
            setRingColor(mRingFill[k], kInk);
            setSpan(mRingFill[k], start, start + 90);
        }
        else if (current)
        {
            int32_t within = static_cast<int32_t>(s.elapsedMs) -
                             static_cast<int32_t>(k) * static_cast<int32_t>(brush::kQuadrantMs);
            if (within < 0)
            {
                within = 0;
            }
            if (within > static_cast<int32_t>(brush::kQuadrantMs))
            {
                within = static_cast<int32_t>(brush::kQuadrantMs);
            }
            const int32_t span = (within * 90) / static_cast<int32_t>(brush::kQuadrantMs);
            setRingColor(mRingFill[k], kInk);
            setSpan(mRingFill[k], start, start + span);
        }
        else
        {
            setSpan(mRingFill[k], start, start);
        }
    }

    // The amber arc is the only "SELECT acts now" mark, so it must not outlive
    // the action: during the three-second Ready count SELECT is inert (it only
    // serves on Timer in Idle, Running, Paused and Done), and the arc stays
    // hidden until the clock owns the face.
    Draw::setHidden(mActionArc, prep);

    // --- Upper band: the zone, the count, or what the session produced ------
    char clock[8];
    char stateLine[24] = "";
    if (done)
    {
        const bool early = (s.flags & brush::Message::FLAG_ENDED_EARLY) != 0u;
        setText(mQuadrantName, early ? "Ended early" : "Done");
        setTextColor(mQuadrantName, kInk);
        // The streak, in the same words the Today face uses.
        std::snprintf(stateLine, sizeof stateLine, "%u-day streak",
                      static_cast<unsigned>(s.streak));
        formatElapsed(clock, sizeof clock, s.elapsedMs);
    }
    else if (prep)
    {
        // "Ready" and a three-second count in the big digits: the wearer needs
        // both hands back before the clock is worth anything.
        setText(mQuadrantName, "Ready");
        setTextColor(mQuadrantName, kMist);
        const uint32_t left = (static_cast<uint32_t>(s.prepRemainingMs) + 999u) / 1000u;
        std::snprintf(clock, sizeof clock, "%u", static_cast<unsigned>(left == 0u ? 1u : left));
    }
    else if (live)
    {
        const uint8_t q = (s.quadrant < 4u) ? s.quadrant : 3u;
        setText(mQuadrantName, kQuadrantName[q]);
        setTextColor(mQuadrantName, kMist);
        if (paused)
        {
            // The word, not a hue: a gold ring said "stopped" only to a wearer
            // who could see the difference.
            std::snprintf(stateLine, sizeof stateLine, "PAUSED");
        }
        const uint32_t remaining = mModel.haveState() ? s.remainingMs : brush::kSessionMs;
        formatClock(clock, sizeof clock, remaining);
    }
    else
    {
        setText(mQuadrantName, "Brush");
        setTextColor(mQuadrantName, kMist);
        // Before the first snapshot the service has not said anything yet; the
        // honest default is a full session, not the struct's zero.
        const uint32_t remaining = mModel.haveState() ? s.remainingMs : brush::kSessionMs;
        formatClock(clock, sizeof clock, remaining);
    }

    setText(mCountdown, clock);
    setTextColor(mCountdown, Col::WHITE);

    // --- The zone banner, inverted, for 1.5 s after a zone change ---------
    const uint32_t now = mModel.nowMs();
    if (running && s.quadrant != mLastZone && s.quadrant < 4u)
    {
        mBannerUntil = now + 1500u;
    }
    mLastZone = s.quadrant;

    const bool banner = running && (now < mBannerUntil) && (s.quadrant < 4u);
    Draw::setHidden(mZoneBanner, !banner);
    Draw::setHidden(mZoneBannerText, !banner);
    if (banner)
    {
        setText(mZoneBannerText, kQuadrantName[s.quadrant]);
        // The name is said twice for a second and a half - once inverted, once
        // where it always sits - so the change is unmissable with the watch at
        // arm's length and both hands in the sink.
        Draw::setHidden(mQuadrantName, true);
    }
    else
    {
        Draw::setHidden(mQuadrantName, false);
    }

    // --- Done: the green check, beside the streak ------------------------
    // Only a full two minutes earns the marks. A session ended early keeps the
    // words ("Ended early", the elapsed time, the streak in mist) but no check
    // and no green: a 0:00 cancel must not look like success.
    const bool full = done && ((s.flags & brush::Message::FLAG_ENDED_EARLY) == 0u);
    Draw::setHidden(mDoneCheck, !full);
    setTextColor(mDoneStreak, full ? kDone : kMist);

    setText(mDoneStreak, stateLine);
    Draw::setHidden(mDoneStreak, stateLine[0] == '\0');

    // --- The log line (the simulator's test surface) ----------------------
    char line[80];
    if (done)
    {
        const char* what = ((s.flags & brush::Message::FLAG_ENDED_EARLY) != 0u) ? "Ended early"
                                                                               : "Done";
        std::snprintf(line, sizeof line, "face Timer summary '%s' %s %u/4", what, clock,
                      static_cast<unsigned>(s.quadrantsDone));
    }
    else if (prep)
    {
        std::snprintf(line, sizeof line, "face Timer prep %s", clock);
    }
    else if (running)
    {
        const uint8_t q = (s.quadrant < 4u) ? s.quadrant : 3u;
        std::snprintf(line, sizeof line, "face Timer q=%u '%s' %s%s", static_cast<unsigned>(q),
                      kQuadrantName[q], clock, banner ? " banner" : "");
    }
    else if (paused)
    {
        std::snprintf(line, sizeof line, "face Timer paused q=%u %s",
                      static_cast<unsigned>(s.quadrant), clock);
    }
    else if (idle)
    {
        std::snprintf(line, sizeof line, "face Timer idle");
    }
    else
    {
        std::snprintf(line, sizeof line, "face Timer ?");
    }
    logLine(line);
}

void MainScreen::drawToday()
{
    const brush::Message::State& s = mModel.state();

    // The two half-days come from the week mask's last day: bit 26 morning,
    // bit 27 evening - the same two bits the Week grid's last row reads, which
    // is what stops the two faces disagreeing about one instant.
    const bool morning = ((s.weekMask >> (2u * 13u)) & 0x1u) != 0u;
    const bool evening = ((s.weekMask >> (2u * 13u + 1u)) & 0x1u) != 0u;
    const bool any     = (s.todayTicks & 0x01u) != 0u;

    Draw::setHidden(mMorningDone, !morning);
    Draw::setHidden(mMorningOpen, morning);
    Draw::setHidden(mEveningDone, !evening);
    Draw::setHidden(mEveningOpen, evening);

    char buf[32];
    std::snprintf(buf, sizeof buf, "%u-day streak", static_cast<unsigned>(s.streak));
    setText(mStreak, buf);

    // One state line: the last brush, on the watch's own 24-hour clock, with the
    // day when it was not today. "Yesterday" is a word because the face has no
    // date to print: the app carries no calendar, only a day count.
    char when[16];
    if (s.lastDayAge == 0u)
    {
        std::snprintf(buf, sizeof buf, "Last brush %02u:%02u",
                      static_cast<unsigned>(s.lastHour), static_cast<unsigned>(s.lastMinute));
        std::snprintf(when, sizeof when, "%02u:%02u", static_cast<unsigned>(s.lastHour),
                      static_cast<unsigned>(s.lastMinute));
    }
    else if (s.lastDayAge == 1u)
    {
        std::snprintf(buf, sizeof buf, "Yesterday %02u:%02u",
                      static_cast<unsigned>(s.lastHour), static_cast<unsigned>(s.lastMinute));
        std::snprintf(when, sizeof when, "yesterday");
    }
    else
    {
        std::snprintf(buf, sizeof buf, "No brushes yet");
        std::snprintf(when, sizeof when, "-");
    }
    setText(mTodayState, buf);

    char line[80];
    if (!any)
    {
        std::snprintf(line, sizeof line, "face Today 'Not yet today' last=%s", when);
        logLine(line);
        return;
    }

    std::snprintf(line, sizeof line, "face Today morning=%u evening=%u streak=%u last=%s",
                  morning ? 1u : 0u, evening ? 1u : 0u, static_cast<unsigned>(s.streak), when);
    logLine(line);
}

void MainScreen::drawWeek()
{
    const brush::Message::State& s = mModel.state();

    // The last seven days, today last. The snapshot carries fourteen and the
    // older seven are deliberately not drawn: seven rows of two marks is what
    // fits the glass at a size a wet hand can read.
    for (uint8_t i = 0; i < 7; ++i)
    {
        const uint32_t slot  = static_cast<uint32_t>(7u + i);   // 7..13, 13 = today
        const bool     today = (i == 6u);

        // Weekday of that slot: 14 is two whole weeks, so slot s has weekday
        // (weekdayToday + s + 1) % 7 in a Monday-first week.
        const uint8_t wd = static_cast<uint8_t>(
            (static_cast<uint8_t>(s.weekdayToday) + slot + 1u) % 7u);
        char initial[2] = {kWeekdayInitial[wd], '\0'};
        setText(mWeekInitial[i], initial);
        setTextColor(mWeekInitial[i], today ? kInk : Col::WHITE);

        for (uint8_t col = 0; col < 2; ++col)
        {
            const bool brushed = ((s.weekMask >> (2u * slot + col)) & 0x1u) != 0u;
            // Today is not over: a half-day not brushed yet is a dash (still to
            // come), not a ring (missed). Every earlier day here is finished, so
            // its gap is a miss.
            const bool ahead = today && !brushed;

            Draw::setHidden(mWeekDone[col][i], !brushed);
            Draw::setHidden(mWeekOpen[col][i], brushed || ahead);
            Draw::setHidden(mWeekAhead[col][i], !ahead);
        }
    }

    char line[48];
    std::snprintf(line, sizeof line, "face Week mask=0x%08lx wd=%c",
                  static_cast<unsigned long>(s.weekMask),
                  kWeekdayInitial[static_cast<uint8_t>(s.weekdayToday) % 7u]);
    logLine(line);
}

void MainScreen::drawMenu()
{
    const brush::Message::State& s = mModel.state();

    char buf[40];
    if (mModel.exportPending() || s.exportState == brush::Message::EXPORT_NONE)
    {
        std::snprintf(buf, sizeof buf, "sessions.csv -> USB");
        setTextColor(mMenuDest, kMist);
    }
    else if (s.exportState == brush::Message::EXPORT_OK)
    {
        // The count AND the destination: a number on its own does not say where
        // the file went, and USB is the socket the wearer can actually find.
        std::snprintf(buf, sizeof buf, "%u sessions -> USB",
                      static_cast<unsigned>(s.exportRows));
        setTextColor(mMenuDest, kInk);
    }
    else
    {
        // White, not red: C0 00 00 on black is 3.2:1, under the 4.5:1 a text line
        // needs, and the words already say which failure it was.
        const bool noSessions = (s.exportFail == brush::Message::EXPORT_FAIL_NO_SESSIONS);
        std::snprintf(buf, sizeof buf, "%s", noSessions ? "no sessions" : "write failed");
        setTextColor(mMenuDest, Col::WHITE);
    }
    setText(mMenuDest, buf);

    char line[80];
    std::snprintf(line, sizeof line, "face Menu '%s'", lv_label_get_text(mMenuDest));
    logLine(line);
}

void MainScreen::logLine(const char* line)
{
    if (std::strcmp(line, mLastLog) == 0)
    {
        return;
    }
    std::snprintf(mLastLog, sizeof mLastLog, "%s", line);
    LOG_INFO("%s\n", line);
}
