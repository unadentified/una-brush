/**
 ******************************************************************************
 * @file    SessionFileDevice.cpp
 * @brief   sessions.jsonl over the kernel's file system - see
 *          SessionFileDevice.hpp.
 ******************************************************************************
 */

#include "SessionFileDevice.hpp"

#include <cstring>

namespace brush
{

SessionFileDevice::SessionFileDevice(SDK::Interface::IFileSystem& fs)
    : mFs(fs)
{
}

void SessionFileDevice::ensureDirectory() const
{
    const char* slash = nullptr;
    for (const char* p = kSessionsPath; *p != '\0'; ++p)
    {
        if (*p == '/')
        {
            slash = p;
        }
    }

    // No directory part, or a leading '/' with nothing before it.
    if (slash == nullptr || slash == kSessionsPath)
    {
        return;
    }

    const std::size_t n = static_cast<std::size_t>(slash - kSessionsPath);
    if (n >= SDK::Interface::IFileSystem::skMaxPathLen)
    {
        return;
    }

    char dir[SDK::Interface::IFileSystem::skMaxPathLen];
    std::memcpy(dir, kSessionsPath, n);
    dir[n] = '\0';
    mFs.mkdir(dir);
}

std::size_t SessionFileDevice::readAll(char* out, std::size_t cap)
{
    if (out == nullptr || cap == 0u)
    {
        return 0u;
    }
    if (!mFs.exist(kSessionsPath))
    {
        return 0u;   // nobody has brushed yet: not an error
    }

    auto file = mFs.file(kSessionsPath);
    if (!file || !file->open(false))
    {
        return 0u;
    }

    std::size_t total = 0u;
    while (total < cap)
    {
        std::size_t got = 0u;
        if (!file->read(out + total, cap - total, got) || got == 0u)
        {
            break;
        }
        total += got;
    }
    file->close();

    return total;
}

bool SessionFileDevice::writeAll(const char* data, std::size_t len)
{
    if (data == nullptr)
    {
        return false;
    }

    ensureDirectory();

    auto file = mFs.file(kSessionsPath);
    if (!file || !file->open(true, true))
    {
        return false;
    }

    std::size_t wrote = 0u;
    const bool  ok    = file->write(data, len, wrote);
    file->close();

    return ok && wrote == len;
}

}  // namespace brush
