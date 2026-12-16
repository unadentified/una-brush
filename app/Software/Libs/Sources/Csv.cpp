/**
 ******************************************************************************
 * @file    Csv.cpp
 * @brief   The CSV writer - see Csv.hpp.
 *
 * No heap and no stdio: the ordering works on one static array of at most
 * kSessionWindow records, and every integer is formatted by hand.
 ******************************************************************************
 */

#include "Csv.hpp"

#include <cstring>

#include "Streak.hpp"

namespace brush
{
namespace
{

constexpr std::size_t kRowMax = 64u;   // date(10) + started_at(20) + the rest, with margin

SessionRecord sSorted[kSessionWindow];

std::size_t appendU64(uint64_t v, char* out)
{
    char        tmp[20];
    std::size_t n = 0u;

    if (v == 0u)
    {
        out[0] = '0';
        return 1u;
    }
    while (v > 0u)
    {
        tmp[n++] = static_cast<char>('0' + (v % 10u));
        v /= 10u;
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        out[i] = tmp[n - 1u - i];
    }
    return n;
}

bool needsQuoting(const char* field)
{
    for (const char* p = field; *p != '\0'; ++p)
    {
        if (*p == ',' || *p == '"' || *p == '\n' || *p == '\r')
        {
            return true;
        }
    }
    return false;
}

}  // namespace

void csvEscape(const char* field, char* out, std::size_t cap)
{
    if (out == nullptr || cap == 0u)
    {
        return;
    }
    out[0] = '\0';

    if (field == nullptr)
    {
        return;
    }

    std::size_t n = 0u;

    if (!needsQuoting(field))
    {
        for (const char* p = field; *p != '\0' && n + 1u < cap; ++p)
        {
            out[n++] = *p;
        }
        out[n] = '\0';
        return;
    }

    if (n + 1u < cap)
    {
        out[n++] = '"';
    }
    for (const char* p = field; *p != '\0'; ++p)
    {
        if (*p == '"')
        {
            if (n + 2u >= cap)
            {
                break;
            }
            out[n++] = '"';
            out[n++] = '"';
        }
        else
        {
            if (n + 1u >= cap)
            {
                break;
            }
            out[n++] = *p;
        }
    }
    if (n + 1u < cap)
    {
        out[n++] = '"';
    }
    out[n] = '\0';
}

std::size_t formatCsv(const SessionRecord* r, uint16_t n, int32_t offsetMinutes,
                      char* out, std::size_t cap)
{
    if (out == nullptr || cap == 0u)
    {
        return 0u;
    }
    out[0] = '\0';

    const std::size_t hlen = std::strlen(kCsvHeader);
    if (hlen + 2u > cap)   // header, its newline, and the terminator
    {
        return 0u;
    }

    std::memcpy(out, kCsvHeader, hlen);
    std::size_t len = hlen;
    out[len++] = '\n';
    out[len]   = '\0';

    if (r == nullptr || n == 0u)
    {
        return len;
    }

    // Newest first, ties keeping the input order: an insertion sort is stable
    // when it only moves an element past a STRICTLY older one.
    const uint16_t count = (n > kSessionWindow) ? kSessionWindow : n;
    for (uint16_t i = 0u; i < count; ++i)
    {
        sSorted[i] = r[i];
    }
    for (uint16_t i = 1u; i < count; ++i)
    {
        const SessionRecord key = sSorted[i];
        uint16_t j = i;
        while (j > 0u && sSorted[j - 1u].startedAt < key.startedAt)
        {
            sSorted[j] = sSorted[j - 1u];
            --j;
        }
        sSorted[j] = key;
    }

    for (uint16_t i = 0u; i < count; ++i)
    {
        const SessionRecord& rec = sSorted[i];

        char        tmp[kRowMax];
        std::size_t k = 0u;

        char date[16];
        formatDay(localDayIndex(rec.startedAt, offsetMinutes), date, sizeof date);
        const std::size_t dlen = std::strlen(date);
        std::memcpy(tmp + k, date, dlen);
        k += dlen;

        tmp[k++] = ',';
        k += appendU64(rec.startedAt, tmp + k);
        tmp[k++] = ',';
        k += appendU64(rec.elapsedSec, tmp + k);
        tmp[k++] = ',';
        k += appendU64(rec.quadrantsDone, tmp + k);
        tmp[k++] = ',';
        tmp[k++] = rec.endedEarly ? '1' : '0';
        tmp[k]   = '\0';

        // Whole rows only: a cap that cannot hold this row ends the file here.
        if (len + k + 2u > cap)
        {
            break;
        }
        std::memcpy(out + len, tmp, k);
        len += k;
        out[len++] = '\n';
        out[len]   = '\0';
    }

    return len;
}

}  // namespace brush
