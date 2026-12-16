/**
 ******************************************************************************
 * @file    Csv.hpp
 * @brief   The session list as CSV, for the export face and the USB bridge.
 *
 * One row per session, newest first, with the date in the wearer's local frame
 * (from the injected offset, never from localtime()). This header includes only
 * the C++ standard library.
 ******************************************************************************
 */

#ifndef BRUSH_CSV_HPP
#define BRUSH_CSV_HPP

#include <cstddef>
#include <cstdint>

#include "Session.hpp"

namespace brush
{

constexpr const char* kCsvHeader = "date,started_at,seconds,quadrants,ended_early";

/**
 * @brief Header plus one row per session, newest first by startedAt (ties keep
 *        the input order, matching SessionStore::load).
 *
 * Truncates cleanly - a row is written whole or not at all - and returns the
 * bytes written. Returns 0 when cap cannot hold even the header.
 *
 * At most kSessionWindow records are considered, which is the whole of what the
 * store keeps.
 */
std::size_t formatCsv(const SessionRecord* r, uint16_t n, int32_t offsetMinutes,
                      char* out, std::size_t cap);

/**
 * @brief RFC 4180 quoting: a field containing a comma, a double quote or a line
 *        break is wrapped in quotes, and inner quotes are doubled.
 *
 * Public because the v1 CSV has a fixed numeric schema and nothing to quote,
 * while the export face will gain a label column; this is where that rule is
 * tested. Truncates rather than overflowing, and always NUL-terminates.
 */
void csvEscape(const char* field, char* out, std::size_t cap);

}  // namespace brush

#endif  // BRUSH_CSV_HPP
