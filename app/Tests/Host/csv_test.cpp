/**
 ******************************************************************************
 * @file    csv_test.cpp
 * @brief   The CSV writer: the exact header, newest-first ordering, the
 *          local date column, 1/0 for the early flag, RFC 4180 quoting, and
 *          truncation that never leaves half a row.
 *
 * Fixed instants and an injected offset: nothing here reads a clock or a
 * timezone.
 ******************************************************************************
 */

#include <cstring>

#include "TestHarness.hpp"

#include "Csv.hpp"
#include "Session.hpp"

using brush::SessionRecord;
using brush::csvEscape;
using brush::formatCsv;
using brush::kCsvHeader;

namespace
{

constexpr uint64_t kJan30 = 1769774400ull;   // 2026-01-30 12:00Z
constexpr uint64_t kJan31 = 1769860800ull;   // 2026-01-31 12:00Z
constexpr uint64_t kFeb01 = 1769947200ull;   // 2026-02-01 12:00Z

SessionRecord rec(uint64_t startedAt, uint16_t elapsedSec, uint8_t quads, bool early)
{
    SessionRecord r;
    r.startedAt     = startedAt;
    r.elapsedSec    = elapsedSec;
    r.quadrantsDone = quads;
    r.endedEarly    = early;
    return r;
}

}  // namespace

TEST(csv, header_is_exact)
{
    EXPECT_STR_EQ(kCsvHeader, "date,started_at,seconds,quadrants,ended_early");
}

TEST(csv, an_empty_list_is_just_the_header)
{
    char out[256];
    const std::size_t n = formatCsv(nullptr, 0u, 0, out, sizeof out);
    EXPECT_STR_EQ(out, "date,started_at,seconds,quadrants,ended_early\n");
    EXPECT_EQ(n, std::strlen(out));
}

TEST(csv, rows_are_newest_first_with_the_local_date)
{
    // Deliberately handed over oldest first: the writer must order them.
    SessionRecord r[3];
    r[0] = rec(kJan30, 60u, 2u, true);
    r[1] = rec(kJan31, 105u, 3u, true);
    r[2] = rec(kFeb01, 120u, 4u, false);

    char out[512];
    const std::size_t n = formatCsv(r, 3u, 0, out, sizeof out);

    EXPECT_STR_EQ(out,
                  "date,started_at,seconds,quadrants,ended_early\n"
                  "2026-02-01,1769947200,120,4,0\n"
                  "2026-01-31,1769860800,105,3,1\n"
                  "2026-01-30,1769774400,60,2,1\n");
    EXPECT_EQ(n, std::strlen(out));
}

TEST(csv, ties_keep_the_input_order)
{
    SessionRecord r[2];
    r[0] = rec(kJan31, 60u, 2u, false);
    r[1] = rec(kJan31, 120u, 4u, false);

    char out[256];
    formatCsv(r, 2u, 0, out, sizeof out);

    // Same startedAt: the first one given stays first.
    const char* p60  = std::strstr(out, "1769860800,60,2,0");
    const char* p120 = std::strstr(out, "1769860800,120,4,0");
    EXPECT_TRUE(p60 != nullptr);
    EXPECT_TRUE(p120 != nullptr);
    EXPECT_TRUE(p60 < p120);
}

TEST(csv, the_date_column_uses_the_injected_offset)
{
    // 2026-01-31 23:30Z: February in a +60 frame.
    SessionRecord r[1];
    r[0] = rec(kJan31 + 11ull * 3600ull + 30ull * 60ull, 120u, 4u, false);

    char utc[256];
    formatCsv(r, 1u, 0, utc, sizeof utc);
    EXPECT_TRUE(std::strstr(utc, "\n2026-01-31,") != nullptr);

    char local[256];
    formatCsv(r, 1u, 60, local, sizeof local);
    EXPECT_TRUE(std::strstr(local, "\n2026-02-01,") != nullptr);
}

TEST(csv, ended_early_is_one_or_zero)
{
    SessionRecord r[2];
    r[0] = rec(kJan30, 120u, 4u, false);
    r[1] = rec(kJan31, 105u, 3u, true);

    char out[256];
    formatCsv(r, 2u, 0, out, sizeof out);
    EXPECT_TRUE(std::strstr(out, "105,3,1\n") != nullptr);
    EXPECT_TRUE(std::strstr(out, "120,4,0\n") != nullptr);
}

TEST(csv, escape_quotes_a_field_containing_a_comma)
{
    char out[64];
    csvEscape("upper, left", out, sizeof out);
    EXPECT_STR_EQ(out, "\"upper, left\"");
}

TEST(csv, escape_doubles_inner_quotes)
{
    char out[64];
    csvEscape("the 6\" rule", out, sizeof out);
    EXPECT_STR_EQ(out, "\"the 6\"\" rule\"");

    char only[64];
    csvEscape("\"", only, sizeof only);
    EXPECT_STR_EQ(only, "\"\"\"\"");
}

TEST(csv, escape_quotes_a_field_containing_a_line_break)
{
    char out[64];
    csvEscape("two\nlines", out, sizeof out);
    EXPECT_STR_EQ(out, "\"two\nlines\"");
}

TEST(csv, escape_leaves_a_plain_field_alone)
{
    char out[64];
    csvEscape("Upper left", out, sizeof out);
    EXPECT_STR_EQ(out, "Upper left");

    char empty[8];
    csvEscape("", empty, sizeof empty);
    EXPECT_STR_EQ(empty, "");
}

TEST(csv, escape_never_overflows_a_short_buffer)
{
    char out[6];
    csvEscape("a,comma,field", out, sizeof out);
    EXPECT_EQ(std::strlen(out) < sizeof out, true);   // NUL-terminated inside the buffer
    EXPECT_TRUE(out[0] == '"');
}

TEST(csv, format_refuses_a_capacity_that_cannot_hold_the_header)
{
    char out[64];
    const std::size_t hlen = std::strlen(kCsvHeader);

    EXPECT_EQ(formatCsv(nullptr, 0u, 0, out, hlen + 1u), 0u);
    EXPECT_STR_EQ(out, "");

    // header + its newline + the terminator is exactly enough.
    EXPECT_EQ(formatCsv(nullptr, 0u, 0, out, hlen + 2u), hlen + 1u);
    EXPECT_STR_EQ(out, "date,started_at,seconds,quadrants,ended_early\n");
}

TEST(csv, truncation_drops_whole_rows_only)
{
    SessionRecord r[3];
    r[0] = rec(kJan30, 60u, 2u, true);
    r[1] = rec(kJan31, 105u, 3u, true);
    r[2] = rec(kFeb01, 120u, 4u, false);

    char full[512];
    const std::size_t fullLen = formatCsv(r, 3u, 0, full, sizeof full);
    EXPECT_TRUE(fullLen > 0u);

    // One byte short of the whole thing plus its terminator: the oldest row
    // goes, and the rest is intact.
    char cut[512];
    const std::size_t cutLen = formatCsv(r, 3u, 0, cut, fullLen);
    EXPECT_TRUE(cutLen < fullLen);
    EXPECT_EQ(cut[cutLen - 1u], '\n');
    EXPECT_EQ(cutLen, std::strlen(cut));
    EXPECT_TRUE(std::strstr(cut, "2026-01-30") == nullptr);
    EXPECT_TRUE(std::strstr(cut, "2026-01-31") != nullptr);

    // Exactly enough for everything including the terminator: nothing is dropped.
    char exact[512];
    EXPECT_EQ(formatCsv(r, 3u, 0, exact, fullLen + 1u), fullLen);
    EXPECT_STR_EQ(exact, full);
}

TEST(csv, a_single_row_that_does_not_fit_is_not_half_written)
{
    SessionRecord r[1];
    r[0] = rec(kJan31, 120u, 4u, false);

    char full[256];
    const std::size_t fullLen = formatCsv(r, 1u, 0, full, sizeof full);

    char cut[256];
    const std::size_t cutLen = formatCsv(r, 1u, 0, cut, fullLen);
    EXPECT_EQ(cutLen, std::strlen(kCsvHeader) + 1u);   // header and its newline only
    EXPECT_EQ(cut[cutLen - 1u], '\n');
}
