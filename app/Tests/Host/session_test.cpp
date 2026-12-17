/**
 ******************************************************************************
 * @file    session_test.cpp
 * @brief   The session record and its JSONL store: the line format, the
 *          tolerant parse, the round trip, the newest-first read and the
 *          400-session rolling window.
 *
 * Storage is an in-memory SessionFile, which is exactly what the seam is for:
 * the real parse/append/window logic runs, with no watch and no file system.
 ******************************************************************************
 */

#include <cstring>
#include <string>

#include "TestHarness.hpp"

#include "Session.hpp"

using brush::SessionRecord;
using brush::SessionStore;
using brush::SessionFile;
using brush::kSessionWindow;

namespace
{

class MemFile : public SessionFile
{
public:
    std::string data;

    bool readAll(char* out, std::size_t cap, std::size_t& len) override
    {
        const std::size_t n = data.size() < cap ? data.size() : cap;
        if (n > 0u)
        {
            std::memcpy(out, data.data(), n);
        }
        len = n;
        return true;
    }

    bool writeAll(const char* in, std::size_t len) override
    {
        data.assign(in, len);
        return true;
    }
};

/// A backing file that cannot be read at all, and counts writes so a test can
/// prove append never rewrote what it could not read.
class BrokenFile : public SessionFile
{
public:
    int writes = 0;

    bool readAll(char* out, std::size_t cap, std::size_t& len) override
    {
        (void)out;
        (void)cap;
        len = 0u;
        return false;
    }

    bool writeAll(const char* in, std::size_t len) override
    {
        (void)in;
        (void)len;
        ++writes;
        return true;
    }
};

/// Count the complete lines in the backing store.
std::size_t lineCount(const MemFile& f)
{
    std::size_t n = 0u;
    for (char ch : f.data)
    {
        if (ch == '\n')
        {
            ++n;
        }
    }
    return n;
}

SessionRecord rec(uint64_t startedAt, uint16_t elapsedSec, uint8_t quadrants, bool early)
{
    SessionRecord r;
    r.startedAt     = startedAt;
    r.elapsedSec    = elapsedSec;
    r.quadrantsDone = quadrants;
    r.endedEarly    = early;
    return r;
}

}  // namespace

TEST(session, format_line_is_the_pinned_shape)
{
    char        buf[128];
    SessionRecord r = rec(1700000000ull, 120u, 4u, false);

    const std::size_t n = SessionStore::formatLine(r, buf, sizeof buf);
    EXPECT_EQ(n, 78u);
    EXPECT_STR_EQ(buf,
                  "{\"startedAt\":1700000000,\"elapsedSec\":120,\"quadrantsDone\":4,\"endedEarly\":false}");
}

TEST(session, format_line_writes_the_early_flag)
{
    char        buf[128];
    SessionRecord r = rec(1ull, 105u, 3u, true);

    const std::size_t n = SessionStore::formatLine(r, buf, sizeof buf);
    EXPECT_TRUE(n > 0u);
    EXPECT_STR_EQ(buf, "{\"startedAt\":1,\"elapsedSec\":105,\"quadrantsDone\":3,\"endedEarly\":true}");
}

TEST(session, format_line_refuses_a_buffer_that_cannot_hold_the_line)
{
    char        buf[8];
    SessionRecord r = rec(1700000000ull, 120u, 4u, false);
    EXPECT_EQ(SessionStore::formatLine(r, buf, sizeof buf), 0u);
}

TEST(session, parse_line_round_trips)
{
    char        buf[128];
    SessionRecord in = rec(1700000000ull, 119u, 3u, true);
    const std::size_t n = SessionStore::formatLine(in, buf, sizeof buf);

    SessionRecord out;
    EXPECT_TRUE(SessionStore::parseLine(buf, n, out));
    EXPECT_EQ(out.startedAt, in.startedAt);
    EXPECT_EQ(out.elapsedSec, in.elapsedSec);
    EXPECT_EQ(out.quadrantsDone, in.quadrantsDone);
    EXPECT_TRUE(out.endedEarly);
}

TEST(session, parse_line_tolerates_a_trailing_newline_and_spaces)
{
    const char* line = "  {\"startedAt\":42,\"elapsedSec\":30,\"quadrantsDone\":1,\"endedEarly\":false} \r\n";
    SessionRecord out;
    EXPECT_TRUE(SessionStore::parseLine(line, std::strlen(line), out));
    EXPECT_EQ(out.startedAt, 42ull);
    EXPECT_EQ(out.elapsedSec, 30);
    EXPECT_EQ(out.quadrantsDone, 1);
    EXPECT_TRUE(!out.endedEarly);
}

TEST(session, parse_line_ignores_unknown_keys)
{
    // A string value with a comma and a nested object both have to be stepped
    // over without derailing the keys that follow.
    const char* line =
        "{\"label\":\"upper, left\",\"meta\":{\"a\":1},\"startedAt\":7,"
        "\"elapsedSec\":60,\"quadrantsDone\":2,\"endedEarly\":false}";
    SessionRecord out;
    EXPECT_TRUE(SessionStore::parseLine(line, std::strlen(line), out));
    EXPECT_EQ(out.startedAt, 7ull);
    EXPECT_EQ(out.quadrantsDone, 2);
}

TEST(session, parse_line_rejects_a_blank_line)
{
    SessionRecord out;
    EXPECT_TRUE(!SessionStore::parseLine("", 0u, out));
    EXPECT_TRUE(!SessionStore::parseLine("\n", 1u, out));
    EXPECT_TRUE(!SessionStore::parseLine("   \r\n", 5u, out));
}

TEST(session, parse_line_rejects_a_line_cut_mid_object)
{
    // The power-loss case: the write stopped halfway. It must be skipped, not
    // read past the end.
    const char* line = "{\"startedAt\":1700000000,\"elapsedSec\":12";
    SessionRecord out;
    EXPECT_TRUE(!SessionStore::parseLine(line, std::strlen(line), out));
}

TEST(session, parse_line_rejects_a_non_object)
{
    SessionRecord out;
    const char* arr = "[1,2,3]";
    EXPECT_TRUE(!SessionStore::parseLine(arr, std::strlen(arr), out));
    const char* num = "42";
    EXPECT_TRUE(!SessionStore::parseLine(num, std::strlen(num), out));
}

TEST(session, parse_line_rejects_a_missing_required_value)
{
    const char* line = "{\"startedAt\":1,\"elapsedSec\":2,\"quadrantsDone\":1}";
    SessionRecord out;
    EXPECT_TRUE(!SessionStore::parseLine(line, std::strlen(line), out));
}

TEST(session, parse_line_rejects_quadrants_outside_the_range)
{
    const char* five = "{\"startedAt\":1,\"elapsedSec\":2,\"quadrantsDone\":5,\"endedEarly\":false}";
    SessionRecord out;
    EXPECT_TRUE(!SessionStore::parseLine(five, std::strlen(five), out));

    const char* four = "{\"startedAt\":1,\"elapsedSec\":2,\"quadrantsDone\":4,\"endedEarly\":false}";
    EXPECT_TRUE(SessionStore::parseLine(four, std::strlen(four), out));
    EXPECT_EQ(out.quadrantsDone, 4);
}

TEST(session, append_then_load_round_trips_newest_first)
{
    MemFile      file;
    SessionStore store(file);

    EXPECT_TRUE(store.append(rec(1000ull, 120u, 4u, false)));
    EXPECT_TRUE(store.append(rec(2000ull, 105u, 3u, true)));
    EXPECT_TRUE(store.append(rec(3000ull, 60u, 2u, true)));
    EXPECT_EQ(store.count(), 3);

    SessionRecord out[8];
    const uint16_t n = store.load(out, 8u);
    EXPECT_EQ(n, 3);

    // out[0] is the last line written.
    EXPECT_EQ(out[0].startedAt, 3000ull);
    EXPECT_EQ(out[1].startedAt, 2000ull);
    EXPECT_EQ(out[2].startedAt, 1000ull);

    EXPECT_EQ(out[0].elapsedSec, 60);
    EXPECT_EQ(out[0].quadrantsDone, 2);
    EXPECT_TRUE(out[0].endedEarly);

    EXPECT_EQ(out[1].elapsedSec, 105);
    EXPECT_EQ(out[1].quadrantsDone, 3);
    EXPECT_TRUE(out[1].endedEarly);

    EXPECT_EQ(out[2].elapsedSec, 120);
    EXPECT_EQ(out[2].quadrantsDone, 4);
    EXPECT_TRUE(!out[2].endedEarly);
}

TEST(session, a_corrupt_line_is_skipped_and_the_rest_still_loads)
{
    MemFile file;
    file.data =
        "{\"startedAt\":1000,\"elapsedSec\":120,\"quadrantsDone\":4,\"endedEarly\":false}\n"
        "\n"
        "not json at all\n"
        "{\"startedAt\":2000,\"elapsedSec\":12\n"                     // cut mid-line
        "{\"startedAt\":3000,\"elapsedSec\":60,\"quadrantsDone\":2}\n" // missing endedEarly
        "{\"startedAt\":4000,\"elapsedSec\":30,\"quadrantsDone\":9,\"endedEarly\":true}\n"
        "{\"startedAt\":5000,\"elapsedSec\":90,\"quadrantsDone\":3,\"endedEarly\":true}\n";

    SessionStore store(file);
    SessionRecord out[8];
    const uint16_t n = store.load(out, 8u);

    EXPECT_EQ(n, 2);
    EXPECT_EQ(store.count(), 2);
    EXPECT_EQ(out[0].startedAt, 5000ull);
    EXPECT_EQ(out[1].startedAt, 1000ull);
}

TEST(session, append_after_a_corrupt_line_keeps_the_survivors)
{
    MemFile file;
    file.data =
        "{\"startedAt\":1000,\"elapsedSec\":120,\"quadrantsDone\":4,\"endedEarly\":false}\n"
        "{\"startedAt\":2000,\"elapsedSe\n";   // power loss here

    SessionStore store(file);
    EXPECT_TRUE(store.append(rec(3000ull, 30u, 1u, true)));

    SessionRecord out[8];
    const uint16_t n = store.load(out, 8u);
    EXPECT_EQ(n, 2);
    EXPECT_EQ(out[0].startedAt, 3000ull);
    EXPECT_EQ(out[1].startedAt, 1000ull);

    // And the rewritten file is clean: two lines, both parseable.
    EXPECT_EQ(lineCount(file), 2u);
}

TEST(session, the_rolling_window_keeps_the_newest_400)
{
    MemFile      file;
    SessionStore store(file);

    for (uint64_t i = 0; i <= kSessionWindow; ++i)   // 401 appends
    {
        EXPECT_TRUE(store.append(rec(i, 120u, 4u, false)));
    }

    EXPECT_EQ(store.count(), kSessionWindow);
    EXPECT_EQ(lineCount(file), static_cast<std::size_t>(kSessionWindow));

    SessionRecord out[kSessionWindow];
    const uint16_t n = store.load(out, kSessionWindow);
    EXPECT_EQ(n, kSessionWindow);

    // The oldest is gone; the newest is first.
    EXPECT_EQ(out[0].startedAt, static_cast<uint64_t>(kSessionWindow));
    EXPECT_EQ(out[kSessionWindow - 1u].startedAt, 1ull);

    bool sawZero = false;
    for (uint16_t i = 0; i < n; ++i)
    {
        if (out[i].startedAt == 0ull)
        {
            sawZero = true;
        }
    }
    EXPECT_TRUE(!sawZero);
}

TEST(session, load_honours_a_small_capacity_with_the_newest_first)
{
    MemFile      file;
    SessionStore store(file);
    EXPECT_TRUE(store.append(rec(10ull, 120u, 4u, false)));
    EXPECT_TRUE(store.append(rec(20ull, 120u, 4u, false)));
    EXPECT_TRUE(store.append(rec(30ull, 120u, 4u, false)));

    SessionRecord out[2];
    const uint16_t n = store.load(out, 2u);
    EXPECT_EQ(n, 2);
    EXPECT_EQ(out[0].startedAt, 30ull);
    EXPECT_EQ(out[1].startedAt, 20ull);
    EXPECT_EQ(store.count(), 3);
}

TEST(session, an_empty_store_loads_nothing)
{
    MemFile      file;
    SessionStore store(file);

    SessionRecord out[4];
    EXPECT_EQ(store.load(out, 4u), 0);
    EXPECT_EQ(store.count(), 0);
    EXPECT_TRUE(store.loadOk());   // absent is empty, not unreadable
}

TEST(session, an_unreadable_file_is_not_an_empty_one)
{
    // The export face has to tell these apart: an empty history is a valid
    // export, an unreadable list is a failure with its own reason.
    BrokenFile   file;
    SessionStore store(file);

    SessionRecord out[4];
    EXPECT_EQ(store.load(out, 4u), 0);
    EXPECT_EQ(store.loadOk(), false);

    // And append refuses rather than rewriting what it could not read: a failed
    // read looks like an empty file, and rewriting that would drop the history.
    EXPECT_EQ(store.append(rec(10ull, 120u, 4u, false)), false);
    EXPECT_EQ(file.writes, 0);
}
