/**
 ******************************************************************************
 * @file    CsvFileDevice.cpp
 * @brief   sessions.csv over the kernel's file system - see CsvFileDevice.hpp.
 ******************************************************************************/

#include "CsvFileDevice.hpp"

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

bool CsvFileDevice::open()
{
    if (mFile)
    {
        return mOk;   // already open: one export, one file
    }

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
