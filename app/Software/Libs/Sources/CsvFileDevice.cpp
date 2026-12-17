/**
 ******************************************************************************
 * @file    CsvFileDevice.cpp
 * @brief   sessions.csv over the kernel's file system - see CsvFileDevice.hpp.
 ******************************************************************************/

#include "CsvFileDevice.hpp"

#include <cstring>

namespace brush
{

CsvFileDevice::CsvFileDevice(SDK::Interface::IFileSystem& fs)
    : mFs(fs)
    , mFile(nullptr)
    , mOpened(false)
    , mOk(false)
{
}

CsvFileDevice::~CsvFileDevice()
{
    if (mFile)
    {
        mFile->close();
    }
}

void CsvFileDevice::ensureDirectory() const
{
    // The last slash separates the directory from the name; kCsvPath is now
    // "../SharedData/sessions.csv", so there is always one.
    const char* slash = nullptr;
    for (const char* p = kCsvPath; *p != '\0'; ++p)
    {
        if (*p == '/')
        {
            slash = p;
        }
    }

    if (slash == nullptr || slash == kCsvPath)
    {
        return;
    }

    const std::size_t n = static_cast<std::size_t>(slash - kCsvPath);
    if (n >= SDK::Interface::IFileSystem::skMaxPathLen)
    {
        return;
    }

    char dir[SDK::Interface::IFileSystem::skMaxPathLen];
    std::memcpy(dir, kCsvPath, n);
    dir[n] = '\0';
    mFs.mkdir(dir);
}

bool CsvFileDevice::open()
{
    if (mFile)
    {
        return mOk;   // already open: one export, one file
    }

    ensureDirectory();

    mFile = mFs.file(kCsvPath);
    if (!mFile || !mFile->open(true, true))
    {
        mFile.reset();
        return false;
    }

    mOpened = true;
    mOk     = true;
    return true;
}

bool CsvFileDevice::write(const char* data, std::size_t len)
{
    if (!mFile || data == nullptr || len == 0u)
    {
        return false;
    }

    std::size_t wrote = 0u;
    const bool  ok    = mFile->write(data, len, wrote);
    if (!ok || wrote != len)
    {
        mOk = false;
        return false;
    }
    return true;
}

bool CsvFileDevice::close()
{
    if (!mFile)
    {
        return false;   // nothing was opened, so nothing to finish
    }

    const bool closed = mFile->close();
    mFile.reset();
    return mOk && closed;
}

void CsvFileDevice::discard()
{
    if (!mOpened)
    {
        return;   // open() never truncated anything, so leave what was there
    }

    if (mFile)
    {
        mFile->close();
        mFile.reset();
    }
    mFs.remove(kCsvPath);
    mOk = false;
}

}  // namespace brush
