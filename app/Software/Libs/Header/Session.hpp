/**
 ******************************************************************************
 * @file    Session.hpp
 * @brief   One finished brushing session, and the JSONL store that keeps the
 *          last 400 of them.
 *
 * The store talks to storage through one seam, SessionFile, so the host tests
 * exercise the real parse/append/window logic against memory while the device
 * implements the same seam over SDK::Interface::IFileSystem
 * (SessionFileDevice). This header includes only the C++ standard library.
 *
 * The file format is one JSON object per line, oldest first:
 *   {"startedAt":1700000000,"elapsedSec":120,"quadrantsDone":4,"endedEarly":false}
 *
 * Parsing is tolerant on purpose. A watch can lose power mid-write, so a line
 * cut in half is the expected case, not an exception: an unparseable line is
 * skipped and the rest of the file still loads.
 ******************************************************************************
 */

#ifndef BRUSH_SESSION_HPP
#define BRUSH_SESSION_HPP

#include <cstddef>
#include <cstdint>

namespace brush
{

struct SessionRecord
{
    uint64_t startedAt     = 0;      ///< epoch seconds, UTC
    uint16_t elapsedSec    = 0;      ///< 0..120, paused time excluded
    uint8_t  quadrantsDone = 0;      ///< 0..4
    bool     endedEarly    = false;
};

constexpr uint16_t    kSessionWindow = 400;
constexpr const char* kSessionsPath  = "sessions.jsonl";

/**
 * @brief The one seam between the store and storage.
 *
 * Host tests implement it in memory; the device implements it over
 * SDK::Interface::IFileSystem.
 */
class SessionFile
{
public:
    virtual ~SessionFile() = default;

    /**
     * @brief Read the whole file into out.
     *
     * False when the file could not be read at all - an open or read error.
     * True with len == 0 when there is no file yet or it is empty: nobody has
     * brushed is not a failure, and the export face has to tell "no sessions"
     * apart from "cannot read the list" to report the right reason.
     */
    virtual bool readAll(char* out, std::size_t cap, std::size_t& len) = 0;

    /// Replace the whole file with data.
    virtual bool writeAll(const char* data, std::size_t len) = 0;
};

class SessionStore
{
public:
    explicit SessionStore(SessionFile& file);

    /// Append one record. True when the file holds it afterwards.
    bool append(const SessionRecord& r);

    /// Newest first (out[0] is the last line in the file). Returns how many
    /// records were written, at most cap.
    uint16_t load(SessionRecord* out, uint16_t cap) const;

    /// Whether the last load() could read the file at all. False means the
    /// count it returned says nothing: the list is unreadable, not empty.
    bool loadOk() const { return mLoadOk; }

    /// How many valid records the last successful load/append saw.
    uint16_t count() const { return mCount; }

    /// One line, no trailing newline. False when the line is blank, truncated,
    /// not an object, or missing/invalid a required value.
    static bool parseLine(const char* line, std::size_t len, SessionRecord& out);

    /// The line for one record, no trailing newline. Returns bytes written, or
    /// 0 when cap is too small.
    static std::size_t formatLine(const SessionRecord& r, char* out, std::size_t cap);

private:
    SessionFile&     mFile;
    mutable uint16_t mCount  = 0;
    mutable bool     mLoadOk = true;
};

}  // namespace brush

#endif  // BRUSH_SESSION_HPP
