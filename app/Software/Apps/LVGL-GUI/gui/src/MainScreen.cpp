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
 * The second is the one that matters: the Timer's ring sits at radius 100 with
 * a 6 px stroke, so its inner edge is 97 and no glyph may reach it. The numbers
 * in the comments below are those two bounds at each block's band, and the
 * measured width of the widest string the block can show - measured from the
 * generated faces' own glyph advances (lv_font_conv's adv_w / 16), not guessed.
 *
 * The countdown's widest string is "2:00" (every digit has the same advance),
 * not "0:00": at 72 px it measures 146.8 px of ink and 157.3 px of advance.
 *
 * FONTS. Only Montserrat 14 is compiled into LVGL, so the app ships three of
 * its own faces generated from Poppins-Medium.ttf by the SDK's asset generator
 * (assets/assets.json -> the generated .c files in assets/fonts, committed):
 *     brush_time_72  0x30-0x3A  digits and ':' at 72 px - the countdown
 *     brush_18       0x20-0x7E  18 px - headings, the quadrant name, legends
 *     brush_14       0x20-0x7E  14 px - detail lines, the Week grid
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

/// The arc each quadrant owns, in TouchGFX degrees (0 = 12 o'clock, clockwise).
/// Upper left, upper right, lower left, lower right - the brief's q0..q3, whose
/// order is not the ring's clockwise order past q1.
constexpr int32_t kArcStart[4] = {270, 0, 180, 90};

// --- Deep Current's palette ------------------------------------------------
/// The direction: a recessed instrument dial whose ring is the countdown. Depth
/// is made from two navy steps, not a gradient, because the panel quantises to a
/// 4x4x4 cube and a gradient would band into stripes that look like a fault.
constexpr uint32_t kDialNavy = 0x000040;   ///< plate behind the dial
constexpr uint32_t kDialEdge = 0x004040;   ///< the plate's rim, and the spent ring
constexpr uint32_t kInk      = 0x00C0C0;   ///< live, complete, cyan
constexpr uint32_t kMist     = 0x80C0C0;   ///< secondary ink, a paler cyan

/// Twelve graduations, every 30 degrees, drawn in the 5 px between the dial face
/// (r86) and the plate's edge (r91). {x1, y1, x2, y2}, absolute on the glass.
constexpr int16_t kTickSeg[12][4] = {
    {120, 34, 120, 29}, {163, 46, 166, 41}, {194, 77, 199, 74}, {206, 120, 211, 120},
    {194, 163, 199, 165}, {163, 194, 166, 199}, {120, 206, 120, 211}, {77, 194, 74, 199},
    {46, 163, 41, 166}, {34, 120, 29, 120}, {46, 77, 41, 74}, {77, 46, 74, 41}};

// --- The face pager --------------------------------------------------------
/// Four dots across the top say how many faces there are and which one is in
/// view; a chevron each side says the left-hand buttons move between them.
/// At y = 34 the dots' ink spans x 99..141 (r 88.5) and each chevron x 82..158
/// (r 91.8), inside radius 96; check-circles.py is the authority, not this sum.
constexpr int32_t kPagerY       = 34;
constexpr int32_t kPagerPitch   = 14;
constexpr int32_t kPagerDotR    = 3;
constexpr int32_t kChevronUpX   = 88;
constexpr int32_t kChevronDownX = 152;

// --- Timer face bands ------------------------------------------------------
/// Quadrant name: box y 50..72, h 22 (brush_18), band y = 59.
///   width <= 2*sqrt(108^2 - 59^2) = 180.9,  <= 2*sqrt(96^2 - 59^2) = 151.5
///   widest string "Ended early" = 106.3 measured (advance 106.8)
constexpr int32_t kNameY = 50;
constexpr int32_t kNameX = 20;
constexpr int32_t kNameW = 200;

/// Legend: box y 166..188, h 22 (brush_18), band y = 57.
///   width <= 183.5 (r108), <= 154.5 (r96)
///   widest string "RESUME" = 72.4 measured; the legend names the action, never
///   the button: "R1 start" made a wearer ask what R1 was.
/// The action key: a capsule sunk into the dial with a four-pixel lip beneath it,
/// the way a keycap reads on a physical panel. Sized for the widest label
/// ("RESUME"), because a key that changes width each state looks broken.
constexpr int32_t kKeyX    = 68;
constexpr int32_t kKeyY    = 164;
constexpr int32_t kKeyW    = 104;
constexpr int32_t kKeyH    = 30;
constexpr int32_t kKeyR    = 15;

constexpr int32_t kLegendY = 166;
constexpr int32_t kLegendX = 20;
constexpr int32_t kLegendW = 200;

/// Countdown: brush_time_72's line height is 54, so the box is y 93..147 and the
/// band is y = 0 - the block is exactly centred on the glass.
///   width <= 216.0 (r108), <= 192.0 (r96)
///   widest string "2:00" = 146.8 ink / 157.3 advance measured
/// Its farthest ink corner sits at radius 78.2, i.e. 19 px inside the ring's
/// inner edge.
constexpr int32_t kCountX = 20;
constexpr int32_t kCountW = 200;

// --- Today face bands ------------------------------------------------------
// The band y of every block below is measured from the simulator's own render
// (check-circles.py's ink rows), not worked out from the box: the ink sits a
// little above the box's centre in each face.
/// Title "Today": box y 52..74, ink rows 56..73, band y = 55.
///   <= 185.9 / <= 157.4;  widest "Today" = 57.0 measured
constexpr int32_t kTodayTitleY = 52;

/// Morning / Evening rows: box h 22, pitch 32 from y = 84.
///   morning  ink rows 87..105, band y = 24: <= 210.8 / <= 186.2
///            "Morning" = 72.4 measured
///   evening  ink rows 119..137, band y = 8:  <= 215.3 / <= 191.2
///            "Evening" = 53.8 measured
/// The tick's 10 px dot sits at x 153..163, beyond the right-aligned word, so
/// the band's whole ink is still only 98 / 93 px wide. Both rows are drawn on
/// every Today snapshot; an unfilled half-day is GRAY_DARK, not absent.
/// Right-aligned so the two words end on the same edge with the tick beyond it.
constexpr int32_t kRowX = 40;
constexpr int32_t kRowW = 100;
constexpr int32_t kMorningY = 84;
constexpr int32_t kEveningY = 116;
constexpr int32_t kTickCx = 158;
constexpr int32_t kMorningTickCy = 96;
constexpr int32_t kEveningTickCy = 128;

/// Streak: box y 148..170, ink rows 152..164, band y = 38.
///   <= 201.8 / <= 175.9;  widest "Streak 65535" = 119.0 measured
constexpr int32_t kStreakY = 148;

/// The one state line (brush_14, h 19): box y 172..191, band y = 61..63.
/// It is the widest-band case, the empty copy "Not yet today" with its
/// descender, that fixes the bound: y = 63 -> <= 174.7 / <= 144.0 ("Last
/// 07:12" sits at y = 61, where the bounds are 177.6 / 147.4).
///   widest "No recent session" = 123.3 measured
///   "Yesterday 21:40" = 114.2, "Not yet today" = 93.6, "Last 07:12" = 70.6
/// One label, four states: nothing recorded today, the last session's clock,
/// its day, or nothing in the window. At the widest string the ink's corners
/// reach radius 90.7 (half-width 61.7, lowest ink row 186), inside the 96.
constexpr int32_t kStateY = 172;

// --- Week face bands -------------------------------------------------------
/// Title "Week": box y 36..58, band y = 73.
///   <= 159.2 / <= 124.7;  widest "Week" = 50.3 measured
constexpr int32_t kWeekTitleY = 36;

/// The grid: seven rows per column, 14 days. brush_14's line height is 19 and
/// the pitch is 20, so row i is the box y = 58 + 20i (h 19).
///   row 0  y = 44.5: <= 195.8 / <= 170.4
///   row 6  y = 67.5: <= 168.6 / <= 136.5   <- the binding row
/// The grid starts at 58 rather than lower because the 7th row's tick dots are
/// the lowest ink on the glass: at row 6 the outermost dot (180, 188, r 3)
/// measures radius 93.7, inside the 96 the ring would occupy.
/// A row is one initial (widest glyph "W" = 14.0 measured, well inside both
/// bounds) plus two 3 px tick dots, which are shapes, not glyphs.
constexpr int32_t kWeekGridY   = 58;
constexpr int32_t kWeekRowPitch = 20;
constexpr int32_t kWeekLeftX   = 62;    ///< left column initial box (w 16)
constexpr int32_t kWeekRightX  = 142;   ///< right column initial box (w 16)
constexpr int32_t kWeekInitW   = 16;
constexpr int32_t kWeekDotR    = 3;

// --- Export face bands -----------------------------------------------------
/// Title "Export": box y 86..108, band y = 23.
///   <= 211.0 / <= 186.4;  widest "Export" = 55.1 measured
constexpr int32_t kExportTitleY = 86;

/// State line (brush_14, h 19): box y 116..135, band y = 5.5.
///   <= 215.7 / <= 191.7;  widest "CSV written - 400 rows" = 160.4 measured
/// At 18 px the same line measured 183.3 and reached radius 92.6, 4 px from the
/// ring's inner edge: the row count is folded into one line as the brief asks,
/// and the one line is the 14 px face so the fold fits with room to spare.
constexpr int32_t kExportStateY = 116;

/// Weekday initials, Monday first. Poppins' capitals are wide enough to read at
/// 14 px; the three pairs of identical initials (T/T, S/S) are told apart by
/// their rows, which is what a two-column week grid is for.
constexpr char kWeekdayInitial[7] = {'M', 'T', 'W', 'T', 'F', 'S', 'S'};

/**
 * The quadrant names, one per index. Duplicated from
 * brush::BrushTimer::quadrantName deliberately: that function is compiled into
 * the *service* (and into the host tests) from Libs/Sources/BrushTimer.cpp, and
 * the arm GUI target links no Libs objects - calling it from here would fail
 * the arm link with "undefined reference to brush::BrushTimer::quadrantName"
 * while still passing on the host simulator, which links the Libs sources into
 * the same binary. Keep the two tables identical: BrushTimer.hpp's wording is
 * the source of truth.
 */
constexpr const char* kQuadrantName[4] = {"Upper left", "Upper right", "Lower left", "Lower right"};

/// "M:SS" from a millisecond count, rounded up: a countdown that truncates
/// shows 1:59 for three quarters of the first second.
void formatClock(char* buf, std::size_t n, uint32_t ms)
{
    uint32_t sec = (ms + 999u) / 1000u;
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

/// Aim an arc at a quadrant, or at the part of it that is done. A zero-length
/// span is hidden rather than drawn: lv_arc draws nothing for it, but "nothing"
/// still costs an invalidated object four times a second.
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
/// ASCII only and the arrow has to be a shape. The point arrays outlive the call
/// because lv_line keeps the pointer rather than copying; there is one of each
/// on this screen.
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

}  // namespace

MainScreen::MainScreen(Model& model)
    : mModel(model)
    , mRoot(nullptr)
    , mLastLog{0}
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
    buildExport();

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
        mPager[k] = Draw::dot(mRoot, x0 + k * kPagerPitch, kPagerY, kPagerDotR,
                              (k == 0) ? Col::WHITE : Col::GRAY_DARK);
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
        lv_obj_set_style_line_color(mTick[i], Draw::rgb(Col::TEAL), LV_PART_MAIN);
        lv_obj_set_pos(mTick[i], 0, 0);
    }

    // The dim track: four quadrant arcs, square-ended so they meet exactly and
    // read as one ring.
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

    // A hard bevel instead of a glow: the same string, one step down and in the
    // plate's navy, so the countdown sits in the dial rather than on it.
    // Three faces, two steps apart, in three tones of the same hue: a numeral cut
    // out of the dial rather than printed on it. The panel has no gradients, so
    // the extrusion is three labels, not a shadow effect.
    mDigitsShadow = Draw::label(mRoot, &brush_time_72, "2:00", kCountX,
                                kCy - countH / 2 + 7, kCountW, LV_TEXT_ALIGN_CENTER,
                                kDialEdge);
    mDigitsMid = Draw::label(mRoot, &brush_time_72, "2:00", kCountX,
                             kCy - countH / 2 + 3, kCountW, LV_TEXT_ALIGN_CENTER,
                             Col::TEAL);
    mCountdown = Draw::label(mRoot, &brush_time_72, "2:00", kCountX, kCy - countH / 2,
                             kCountW, LV_TEXT_ALIGN_CENTER, Col::WHITE);

    mKeyLip  = Draw::box(mRoot, kKeyX, kKeyY + 5, kKeyW, kKeyH, kDialEdge, kKeyR);
    mKeyFace = Draw::box(mRoot, kKeyX, kKeyY, kKeyW, kKeyH, Col::TEAL, kKeyR);
    mLegend  = Draw::label(mRoot, &brush_18, "START", kLegendX, kLegendY, kLegendW,
                           LV_TEXT_ALIGN_CENTER, Col::WHITE);
}

void MainScreen::buildToday()
{
    // Two navy plates give the rows a surface to sit on; they are decorative, so
    // an unlit half-day is a dim tick on the same plate, not a missing row.
    mRowPlate[0] = Draw::box(mRoot, 45, 82, 150, 28, kDialNavy, 8);
    mRowPlate[1] = Draw::box(mRoot, 45, 114, 150, 28, kDialNavy, 8);

    mTodayTitle = Draw::label(mRoot, &brush_18, "Today", 20, kTodayTitleY, 200,
                              LV_TEXT_ALIGN_CENTER, kInk);

    mMorningLabel = Draw::label(mRoot, &brush_18, "Morning", kRowX, kMorningY, kRowW,
                                LV_TEXT_ALIGN_RIGHT, Col::WHITE);
    mEveningLabel = Draw::label(mRoot, &brush_18, "Evening", kRowX, kEveningY, kRowW,
                                LV_TEXT_ALIGN_RIGHT, Col::WHITE);

    mMorningTick = Draw::dot(mRoot, kTickCx, kMorningTickCy, 5, Col::TEAL);
    mEveningTick = Draw::dot(mRoot, kTickCx, kEveningTickCy, 5, Col::GRAY_DARK);

    mStreak = Draw::label(mRoot, &brush_18, "Streak 1", 20, kStreakY, 200,
                          LV_TEXT_ALIGN_CENTER, kMist);

    mTodayState = Draw::label(mRoot, &brush_14, "Not yet today", 20, kStateY, 200,
                              LV_TEXT_ALIGN_CENTER, Col::GRAY);
}

void MainScreen::buildWeek()
{
    mWeekTitle = Draw::label(mRoot, &brush_18, "Week", 20, kWeekTitleY, 200,
                             LV_TEXT_ALIGN_CENTER, kInk);

    for (uint8_t i = 0; i < 14; ++i)
    {
        const int32_t x = (i < 7) ? kWeekLeftX : kWeekRightX;
        const int32_t y = kWeekGridY + kWeekRowPitch * (i % 7);
        mWeekInitial[i] = Draw::label(mRoot, &brush_14, "M", x, y, kWeekInitW,
                                      LV_TEXT_ALIGN_CENTER, Col::WHITE);

        // Two ticks per day, morning then evening, to the right of the initial.
        const int32_t dot1 = x + 24;
        const int32_t dot2 = x + 38;
        const int32_t cy   = y + 10;   // the row's text centre (h 19)
        mWeekTick[2 * i]     = Draw::dot(mRoot, dot1, cy, kWeekDotR, Col::GRAY_DARK);
        mWeekTick[2 * i + 1] = Draw::dot(mRoot, dot2, cy, kWeekDotR, Col::GRAY_DARK);
    }
}

void MainScreen::buildExport()
{
    mExportTitle = Draw::label(mRoot, &brush_18, "Export", 20, kExportTitleY, 200,
                               LV_TEXT_ALIGN_CENTER, kInk);
    mExportState = Draw::label(mRoot, &brush_14, "Exporting...", 20, kExportStateY, 200,
                               LV_TEXT_ALIGN_CENTER, Col::GRAY);
}

// --- Visibility ------------------------------------------------------------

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
    Draw::setHidden(mKeyLip, hide);
    Draw::setHidden(mKeyFace, hide);
    Draw::setHidden(mDigitsMid, hide);
    Draw::setHidden(mDigitsShadow, hide);
    Draw::setHidden(mCountdown, hide);
    Draw::setHidden(mLegend, hide);
}

void MainScreen::showToday(bool show)
{
    const bool hide = !show;
    Draw::setHidden(mTodayTitle, hide);
    Draw::setHidden(mMorningLabel, hide);
    Draw::setHidden(mEveningLabel, hide);
    Draw::setHidden(mMorningTick, hide);
    Draw::setHidden(mEveningTick, hide);
    Draw::setHidden(mStreak, hide);
    Draw::setHidden(mTodayState, hide);
    Draw::setHidden(mRowPlate[0], hide);
    Draw::setHidden(mRowPlate[1], hide);
}

void MainScreen::showWeek(bool show)
{
    const bool hide = !show;
    Draw::setHidden(mWeekTitle, hide);
    for (uint8_t i = 0; i < 14; ++i)
    {
        Draw::setHidden(mWeekInitial[i], hide);
    }
    for (uint8_t i = 0; i < 28; ++i)
    {
        Draw::setHidden(mWeekTick[i], hide);
    }
}

void MainScreen::showExport(bool show)
{
    const bool hide = !show;
    Draw::setHidden(mExportTitle, hide);
    Draw::setHidden(mExportState, hide);
}

// --- Drawing ---------------------------------------------------------------

void MainScreen::redraw()
{
    const Model::Face face = mModel.face();

    drawPager();

    showTimer(face == Model::Face::Timer);
    showToday(face == Model::Face::Today);
    showWeek(face == Model::Face::Week);
    showExport(face == Model::Face::Export);

    switch (face)
    {
        case Model::Face::Timer: drawTimer(); break;
        case Model::Face::Today: drawToday(); break;
        case Model::Face::Week: drawWeek(); break;
        case Model::Face::Export: drawExport(); break;
        default: break;
    }
}

void MainScreen::drawPager()
{
    const uint8_t inView = static_cast<uint8_t>(mModel.face());
    for (uint8_t k = 0; k < 4; ++k)
    {
        setBgColor(mPager[k], (k == inView) ? Col::WHITE : Col::GRAY_DARK);
    }
}

void MainScreen::drawTimer()
{
    const brush::Message::State& s = mModel.state();
    const uint8_t st = s.timerState;

    const bool idle    = (st == static_cast<uint8_t>(brush::TimerState::Idle));
    const bool running = (st == static_cast<uint8_t>(brush::TimerState::Running));
    const bool paused  = (st == static_cast<uint8_t>(brush::TimerState::Paused));
    const bool done    = (st == static_cast<uint8_t>(brush::TimerState::Done));

    // --- The ring ----------------------------------------------------------
    // Finished quadrants are full; the quadrant being brushed is filled in
    // proportion to the time spent inside it; the rest of the track stays dim.
    for (uint8_t k = 0; k < 4; ++k)
    {
        const int32_t start = kArcStart[k];

        if (k < s.quadrantsDone)
        {
            setRingColor(mRingFill[k], kInk);
            setSpan(mRingFill[k], start, start + 90);
        }
        else if ((k == s.quadrant) && (running || paused || done))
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
            // Paused keeps the ring gold: the ring is the only element that says
            // "stopped" without a second line of text saying it.
            setRingColor(mRingFill[k], paused ? Col::YELLOW : Col::WHITE);
            setSpan(mRingFill[k], start, start + span);
        }
        else
        {
            setSpan(mRingFill[k], start, start);
        }
    }

    // --- Upper band: where the brush is, or what the session produced ------
    if (done)
    {
        const bool early = (s.flags & brush::Message::FLAG_ENDED_EARLY) != 0u;
        setText(mQuadrantName, early ? "Ended early" : "Full session");
        setTextColor(mQuadrantName, early ? Col::YELLOW : kInk);
    }
    else if (running || paused)
    {
        const uint8_t q = (s.quadrant < 4u) ? s.quadrant : 3u;
        setText(mQuadrantName, kQuadrantName[q]);
        setTextColor(mQuadrantName, running ? kMist : Col::YELLOW);
    }
    else
    {
        setText(mQuadrantName, "Brush");
        setTextColor(mQuadrantName, kMist);
    }

    // --- Centre: the remaining time, or the time the session produced ------
    char clock[8];
    if (done)
    {
        formatElapsed(clock, sizeof clock, s.elapsedMs);
    }
    else
    {
        // Before the first snapshot the service has not said anything yet; the
        // honest default is a full session, not the struct's zero.
        const uint32_t remaining = mModel.haveState() ? s.remainingMs : brush::kSessionMs;
        formatClock(clock, sizeof clock, remaining);
    }
    setText(mCountdown, clock);
    setText(mDigitsMid, clock);
    setText(mDigitsShadow, clock);
    // Paused: grey, so "frozen" is visible without a second line saying so.
    setTextColor(mCountdown, paused ? Col::GRAY : Col::WHITE);

    // --- Bottom: the one action that works right now ----------------------
    char legend[20];
    if (done)
    {
        std::snprintf(legend, sizeof legend, "CLEAR");
    }
    else if (running)
    {
        std::snprintf(legend, sizeof legend, "PAUSE");
    }
    else if (paused)
    {
        std::snprintf(legend, sizeof legend, "RESUME");
    }
    else
    {
        std::snprintf(legend, sizeof legend, "START");
    }
    setText(mLegend, legend);
    setTextColor(mLegend, Col::WHITE);

    // --- The log line (the simulator's test surface) ----------------------
    char line[80];
    if (done)
    {
        const char* what = ((s.flags & brush::Message::FLAG_ENDED_EARLY) != 0u) ? "Ended early"
                                                                               : "Full session";
        std::snprintf(line, sizeof line, "face Timer summary '%s' %s %u/4", what, clock,
                      static_cast<unsigned>(s.quadrantsDone));
    }
    else if (running)
    {
        const uint8_t q = (s.quadrant < 4u) ? s.quadrant : 3u;
        std::snprintf(line, sizeof line, "face Timer q=%u '%s' %s", static_cast<unsigned>(q),
                      kQuadrantName[q], clock);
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

    // The two ticks come from the week mask's last day, not from todayTicks:
    // todayTicks' bit0 means "some session today", so a single evening session
    // sets it and would light the Morning tick as well. The mask carries one bit
    // per half-day (bit 2i morning, 2i+1 evening, i = 13 is today), which is
    // exactly the pair of facts these two rows draw.
    const bool morning = ((s.weekMask >> (2u * 13u)) & 0x1u) != 0u;
    const bool evening = ((s.weekMask >> (2u * 13u + 1u)) & 0x1u) != 0u;
    const bool any     = (s.todayTicks & 0x01u) != 0u;

    // The face is the two rows, the tick in each and the streak: they are drawn
    // on every snapshot, and an empty half-day is GRAY_DARK, which is a fact in
    // exactly the way a lit one is. The empty state is the state line at the
    // bottom - "Not yet today" - never a replacement for these rows.
    setBgColor(mMorningTick, morning ? kInk : Col::GRAY_DARK);
    setBgColor(mEveningTick, evening ? kInk : Col::GRAY_DARK);

    char buf[32];
    std::snprintf(buf, sizeof buf, "Streak %u", static_cast<unsigned>(s.streak));
    setText(mStreak, buf);

    // ONE state line: "Not yet today" while nothing has been recorded today,
    // otherwise the last session in the form its age deserves - its clock when
    // it was today, its day when it was yesterday, and nothing invented when
    // there is no session in the window.
    char when[16];
    char line[80];

    if (!any)
    {
        setText(mTodayState, "Not yet today");
        std::snprintf(when, sizeof when, "%s", (s.lastDayAge == 1u) ? "yesterday" : "-");

        std::snprintf(line, sizeof line, "face Today 'Not yet today' last=%s", when);
        logLine(line);
        return;
    }

    if (s.lastDayAge == 0u)
    {
        std::snprintf(buf, sizeof buf, "Last %02u:%02u", static_cast<unsigned>(s.lastHour),
                      static_cast<unsigned>(s.lastMinute));
        setText(mTodayState, buf);
        std::snprintf(when, sizeof when, "%02u:%02u", static_cast<unsigned>(s.lastHour),
                      static_cast<unsigned>(s.lastMinute));
    }
    else if (s.lastDayAge == 1u)
    {
        std::snprintf(buf, sizeof buf, "Yesterday %02u:%02u", static_cast<unsigned>(s.lastHour),
                      static_cast<unsigned>(s.lastMinute));
        setText(mTodayState, buf);
        std::snprintf(when, sizeof when, "yesterday");
    }
    else
    {
        setText(mTodayState, "No recent session");
        std::snprintf(when, sizeof when, "-");
    }

    std::snprintf(line, sizeof line, "face Today morning=%u evening=%u streak=%u last=%s",
                  morning ? 1u : 0u, evening ? 1u : 0u, static_cast<unsigned>(s.streak), when);
    logLine(line);
}

void MainScreen::drawWeek()
{
    const brush::Message::State& s = mModel.state();

    for (uint8_t i = 0; i < 14; ++i)
    {
        // Day i of the grid, 13 being today. 14 days is two whole weeks, so the
        // weekday is today's plus i, modulo 7: (weekdayToday + i + 1) % 7 is the
        // same thing counted from day 0 = today - 13.
        const uint8_t wd = static_cast<uint8_t>((static_cast<uint8_t>(s.weekdayToday) + i + 1u) % 7u);
        char          initial[2] = {kWeekdayInitial[wd], '\0'};
        setText(mWeekInitial[i], initial);

        // Today's row is the one the wearer looks for first.
        const bool today = (i == 13u);
        setTextColor(mWeekInitial[i], today ? Col::YELLOW_DARK : Col::WHITE);

        const bool morning = ((s.weekMask >> (2u * i)) & 0x1u) != 0u;
        const bool evening = ((s.weekMask >> (2u * i + 1u)) & 0x1u) != 0u;
        setBgColor(mWeekTick[2u * i], morning ? kInk : Col::GRAY_DARK);
        setBgColor(mWeekTick[2u * i + 1u], evening ? kInk : Col::GRAY_DARK);
    }

    char line[48];
    std::snprintf(line, sizeof line, "face Week mask=0x%08lx wd=%c",
                  static_cast<unsigned long>(s.weekMask),
                  kWeekdayInitial[static_cast<uint8_t>(s.weekdayToday) % 7u]);
    logLine(line);
}

void MainScreen::drawExport()
{
    const brush::Message::State& s = mModel.state();

    if (mModel.exportPending() || s.exportState == brush::Message::EXPORT_NONE)
    {
        setText(mExportState, "Exporting...");
        setTextColor(mExportState, Col::GRAY);
    }
    else if (s.exportState == brush::Message::EXPORT_OK)
    {
        char buf[32];
        std::snprintf(buf, sizeof buf, "CSV written - %u rows",
                      static_cast<unsigned>(s.exportRows));
        setText(mExportState, buf);
        setTextColor(mExportState, Col::WHITE);
    }
    else
    {
        // The failure the service named, not a generic one.
        const bool noSessions = (s.exportFail == brush::Message::EXPORT_FAIL_NO_SESSIONS);
        setText(mExportState, noSessions ? "no sessions" : "write failed");
        setTextColor(mExportState, Col::RED);
    }

    char line[80];
    std::snprintf(line, sizeof line, "face Export '%s'", lv_label_get_text(mExportState));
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
