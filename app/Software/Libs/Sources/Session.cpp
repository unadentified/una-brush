/**
 ******************************************************************************
 * @file    Session.cpp
 * @brief   The JSONL session store - see Session.hpp for the format and the
 *          tolerance rules.
 *
 * No heap and no stdio: the worst case is 400 lines of at most kLineMax bytes,
 * so both the read/write buffer and the parsed records are one static buffer
 * each. Integers are formatted by hand rather than through snprintf, which also
 * keeps this translation unit free of the C library.
 ******************************************************************************
 */

#include "Session.hpp"

#include <cstring>

namespace brush
{
namespace
{

/// The longest line formatLine can produce is 88 bytes (78 with a ten-digit
/// startedAt, plus the ten extra digits a full uint64 would take); round up for
/// margin.
constexpr std::size_t kLineMax = 96u;

/// A quadrantsDone outside 0..4 means the line is not a session this app wrote.
constexpr uint64_t kMaxQuadrants = 4u;

/// The worst case the store ever holds: the whole window, and one more while a
/// new line is being appended before the oldest is dropped.
constexpr std::size_t kBufBytes = static_cast<std::size_t>(kSessionWindow) * kLineMax;

char          sBuf[kBufBytes];
SessionRecord sRecs[kSessionWindow + 1u];

/// Keep at most kSessionWindow parsed records, dropping the oldest - a file
/// written by an older build, or hand-edited, must not overrun the buffer.
void pushRecord(SessionRecord* recs, std::size_t& n, const SessionRecord& rec)
{
    if (n == kSessionWindow)
    {
        for (std::size_t i = 1u; i < n; ++i)
        {
            recs[i - 1u] = recs[i];
        }
        --n;
    }
    recs[n++] = rec;
}

std::size_t appendLiteral(char* out, const char* text)
{
    const std::size_t n = std::strlen(text);
    std::memcpy(out, text, n);
    return n;
}

/// Decimal, no sign, no padding. Returns the bytes written (1..20).
std::size_t appendU64(uint64_t v, char* out)
{
    char        tmp[20];
    std::size_t n = 0;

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

// --- A minimal, bounded JSON reader -----------------------------------------

struct Cursor
{
    const char* p;
    const char* e;
};

void skipWs(Cursor& c)
{
    while (c.p < c.e)
    {
        const char ch = *c.p;
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')
        {
            ++c.p;
        }
        else
        {
            break;
        }
    }
}

bool eat(Cursor& c, char ch)
{
    if (c.p < c.e && *c.p == ch)
    {
        ++c.p;
        return true;
    }
    return false;
}

/// Reads a JSON string. Escapes are consumed but not decoded: no key this
/// format writes contains one, and an escaped key is not one of ours. Never
/// reads past c.e, and always NUL-terminates when it fits.
bool readString(Cursor& c, char* out, std::size_t cap, std::size_t& outLen)
{
    if (!eat(c, '"'))
    {
        return false;
    }

    std::size_t n = 0u;
    while (c.p < c.e)
    {
        const char ch = *c.p++;
        if (ch == '"')
        {
            if (out != nullptr && cap > 0u)
            {
                out[n < cap - 1u ? n : cap - 1u] = '\0';
            }
            outLen = n;
            return true;
        }
        if (ch == '\\')
        {
            if (c.p >= c.e)
            {
                return false;
            }
            ++c.p;   // drop the escaped character
            ++n;
            continue;
        }
        if (out != nullptr && n + 1u < cap)
        {
            out[n] = ch;
        }
        ++n;
    }
    return false;   // unterminated
}

bool readUInt(Cursor& c, uint64_t& v)
{
    if (c.p >= c.e || *c.p < '0' || *c.p > '9')
    {
        return false;
    }

    uint64_t acc = 0u;
    while (c.p < c.e && *c.p >= '0' && *c.p <= '9')
    {
        const uint64_t d = static_cast<uint64_t>(*c.p - '0');
        if (acc > (UINT64_MAX - d) / 10u)
        {
            return false;   // would overflow the field: not a value we wrote
        }
        acc = acc * 10u + d;
        ++c.p;
    }

    // A fraction or an exponent means this is not the integer we wrote.
    if (c.p < c.e && (*c.p == '.' || *c.p == 'e' || *c.p == 'E'))
    {
        return false;
    }

    v = acc;
    return true;
}

bool readBool(Cursor& c, bool& v)
{
    if (static_cast<std::size_t>(c.e - c.p) >= 4u && std::memcmp(c.p, "true", 4u) == 0)
    {
        c.p += 4;
        v = true;
        return true;
    }
    if (static_cast<std::size_t>(c.e - c.p) >= 5u && std::memcmp(c.p, "false", 5u) == 0)
    {
        c.p += 5;
        v = false;
        return true;
    }
    return false;
}

/// Step over a value belonging to a key this version does not know, so an
/// unknown key does not invalidate the whole line.
bool skipValue(Cursor& c)
{
    skipWs(c);
    if (c.p >= c.e)
    {
        return false;
    }

    const char ch = *c.p;
    if (ch == '"')
    {
        std::size_t n = 0u;
        return readString(c, nullptr, 0u, n);
    }
    if (ch == '{' || ch == '[')
    {
        int depth = 0;
        while (c.p < c.e)
        {
            if (*c.p == '"')
            {
                std::size_t n = 0u;
                if (!readString(c, nullptr, 0u, n))
                {
                    return false;
                }
                continue;
            }
            const char x = *c.p++;
            if (x == '{' || x == '[')
            {
                ++depth;
            }
            else if (x == '}' || x == ']')
            {
                --depth;
                if (depth == 0)
                {
                    return true;
                }
            }
        }
        return false;
    }

    // Number, true/false/null: run to the next separator at this level.
    const char* start = c.p;
    while (c.p < c.e && *c.p != ',' && *c.p != '}')
    {
        ++c.p;
    }
    return c.p > start;
}

bool keyIs(const char* key, std::size_t len, const char* name)
{
    const std::size_t n = std::strlen(name);
    return len == n && std::memcmp(key, name, n) == 0;
}

}  // namespace

SessionStore::SessionStore(SessionFile& file)
    : mFile(file)
{
}

bool SessionStore::parseLine(const char* line, std::size_t len, SessionRecord& out)
{
    if (line == nullptr || len == 0u)
    {
        return false;
    }

    Cursor c{line, line + len};
    skipWs(c);
    if (!eat(c, '{'))
    {
        return false;
    }

    SessionRecord r;
    bool haveStart   = false;
    bool haveElapsed = false;
    bool haveQuad    = false;
    bool haveEarly   = false;

    skipWs(c);
    if (eat(c, '}'))
    {
        return false;   // an object with no keys is missing every value
    }

    while (true)
    {
        skipWs(c);

        char        key[24];
        std::size_t keyLen = 0u;
        if (!readString(c, key, sizeof key, keyLen))
        {
            return false;
        }

        skipWs(c);
        if (!eat(c, ':'))
        {
            return false;
        }
        skipWs(c);

        if (keyIs(key, keyLen, "startedAt"))
        {
            uint64_t v = 0u;
            if (!readUInt(c, v))
            {
                return false;
            }
            r.startedAt = v;
            haveStart   = true;
        }
        else if (keyIs(key, keyLen, "elapsedSec"))
        {
            uint64_t v = 0u;
            if (!readUInt(c, v) || v > 0xFFFFu)
            {
                return false;
            }
            r.elapsedSec = static_cast<uint16_t>(v);
            haveElapsed  = true;
        }
        else if (keyIs(key, keyLen, "quadrantsDone"))
        {
            uint64_t v = 0u;
            // Outside 0..4 the line is not a session this app wrote.
            if (!readUInt(c, v) || v > kMaxQuadrants)
            {
                return false;
            }
            r.quadrantsDone = static_cast<uint8_t>(v);
            haveQuad        = true;
        }
        else if (keyIs(key, keyLen, "endedEarly"))
        {
            bool v = false;
            if (!readBool(c, v))
            {
                return false;
            }
            r.endedEarly = v;
            haveEarly    = true;
        }
        else
        {
            if (!skipValue(c))
            {
                return false;
            }
        }

        skipWs(c);
        if (eat(c, ','))
        {
            continue;
        }
        if (eat(c, '}'))
        {
            break;
        }
        return false;
    }

    skipWs(c);
    if (c.p != c.e)
    {
        return false;   // anything after the object is not part of the line
    }
    if (!(haveStart && haveElapsed && haveQuad && haveEarly))
    {
        return false;
    }

    out = r;
    return true;
}

std::size_t SessionStore::formatLine(const SessionRecord& r, char* out, std::size_t cap)
{
    if (out == nullptr || cap == 0u)
    {
        return 0u;
    }

    char        tmp[kLineMax];
    std::size_t n = 0u;

    n += appendLiteral(tmp + n, "{\"startedAt\":");
    n += appendU64(r.startedAt, tmp + n);
    n += appendLiteral(tmp + n, ",\"elapsedSec\":");
    n += appendU64(r.elapsedSec, tmp + n);
    n += appendLiteral(tmp + n, ",\"quadrantsDone\":");
    n += appendU64(r.quadrantsDone, tmp + n);
    n += appendLiteral(tmp + n, ",\"endedEarly\":");
    n += appendLiteral(tmp + n, r.endedEarly ? "true" : "false");
    n += appendLiteral(tmp + n, "}");

    if (n + 1u > cap)
    {
        return 0u;
    }

    std::memcpy(out, tmp, n);
    out[n] = '\0';
    return n;
}

bool SessionStore::append(const SessionRecord& r)
{
    // A read that failed would look like an empty file, and rewriting what
    // looks empty would drop every session already there. Refuse instead: the
    // caller logs it and the wearer keeps the history.
    std::size_t used = 0u;
    if (!mFile.readAll(sBuf, kBufBytes, used))
    {
        mLoadOk = false;
        return false;
    }
    mLoadOk = true;

    std::size_t n   = 0u;
    std::size_t pos = 0u;
    while (pos < used)
    {
        std::size_t end = pos;
        while (end < used && sBuf[end] != '\n')
        {
            ++end;
        }

        SessionRecord rec;
        if (parseLine(sBuf + pos, end - pos, rec))
        {
            pushRecord(sRecs, n, rec);
        }

        pos = (end < used) ? end + 1u : end;
    }

    // File order is chronological, so the new record goes at the end.
    sRecs[n++] = r;

    // The window keeps the newest; the oldest lines are the ones to drop.
    if (n > kSessionWindow)
    {
        const std::size_t drop = n - kSessionWindow;
        for (std::size_t i = drop; i < n; ++i)
        {
            sRecs[i - drop] = sRecs[i];
        }
        n = kSessionWindow;
    }

    std::size_t out = 0u;
    for (std::size_t i = 0; i < n; ++i)
    {
        const std::size_t len = formatLine(sRecs[i], sBuf + out, kBufBytes - out);
        if (len == 0u || out + len + 1u > kBufBytes)
        {
            return false;
        }
        out += len;
        sBuf[out++] = '\n';
    }

    if (!mFile.writeAll(sBuf, out))
    {
        return false;
    }

    mCount = static_cast<uint16_t>(n);
    return true;
}

uint16_t SessionStore::load(SessionRecord* out, uint16_t cap) const
{
    std::size_t used = 0u;
    mLoadOk = mFile.readAll(sBuf, kBufBytes, used);

    std::size_t n   = 0u;
    std::size_t pos = 0u;
    while (pos < used)
    {
        std::size_t end = pos;
        while (end < used && sBuf[end] != '\n')
        {
            ++end;
        }

        SessionRecord rec;
        if (parseLine(sBuf + pos, end - pos, rec))
        {
            pushRecord(sRecs, n, rec);
        }

        pos = (end < used) ? end + 1u : end;
    }

    mCount = static_cast<uint16_t>(n);

    if (out == nullptr || cap == 0u)
    {
        return 0u;
    }

    const uint16_t written = (n > cap) ? cap : static_cast<uint16_t>(n);
    for (uint16_t i = 0u; i < written; ++i)
    {
        out[i] = sRecs[n - 1u - i];   // newest first
    }
    return written;
}

}  // namespace brush
