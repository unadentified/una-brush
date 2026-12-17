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
 * The export lands in SharedData, not in the app's own root. Two reasons, both
 * from Docs/shared-data.md: `../SharedData/` is the one writable path that may
 * leave an app's root, and it is visible over USB mass storage - so the file the
 * Menu face promises ("-> USB") is the file the wearer can actually fetch from a
 * desktop. An export written inside Apps/<name>/ is reachable by this app only.
 */
constexpr const char* kCsvPath = "../SharedData/sessions.csv";

/**
 * @brief Where writeCsv sends its bytes, one chunk at a time.
 *
 * The device implements it over SDK::Interface::IFileSystem and appends each
 * chunk to the open file; the host tests implement it in memory and compare the
 * text. The seam exists so an export never needs a buffer the size of the whole
 * file: a 400-session export is 400 small writes, not a 16 KB one.
 */
class CsvSink
{
public:
    virtual ~CsvSink() = default;

    /// Take one chunk. False when it did not land; writeCsv stops there.
    virtual bool write(const char* data, std::size_t len) = 0;
};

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
 * @brief The same bytes formatCsv produces, handed to a sink one line at a time.
 *
 * Header first, then one row per session, newest first, ties keeping the input
 * order - the same ordering rule as formatCsv, so the two can be compared byte
 * for byte. One sink.write per line, newline included, so the largest chunk is
 * one row (well under 64 bytes) and no whole-file buffer is ever needed.
 *
 * Returns the bytes the sink accepted. Returns 0 when the sink refuses a chunk:
 * a successful export always writes at least the header, so 0 is unambiguous,
 * and a refused chunk means the file must not be treated as a finished export.
 */
std::size_t writeCsv(const SessionRecord* r, uint16_t n, int32_t offsetMinutes,
                     CsvSink& sink);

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
