/**
 ******************************************************************************
 * @file    CsvFileDevice.hpp
 * @brief   The device side of the export's sink seam: CsvSink over
 *          SDK::Interface::IFileSystem, writing kCsvPath.
 *
 * Same shape as SessionFileDevice: the SDK stays on this side of the seam, so
 * Csv.cpp keeps compiling on the host with no SDK at all. The difference is the
 * direction - the store replaces a whole small file in one write, while an
 * export streams one line at a time, so this device holds the file open between
 * chunks instead of buffering a text the size of the history.
 *
 * A failed export leaves no file behind: a truncated CSV that looks like a
 * finished one is worse than none, so discard() closes and removes it.
 ******************************************************************************/

#ifndef BRUSH_CSVFILEDEVICE_HPP
#define BRUSH_CSVFILEDEVICE_HPP

#include <cstddef>
#include <memory>

#include "SDK/Interfaces/IFileSystem.hpp"

#include "Csv.hpp"

namespace brush
{

class CsvFileDevice : public CsvSink
{
public:
    explicit CsvFileDevice(SDK::Interface::IFileSystem& fs);
    ~CsvFileDevice() override;

    CsvFileDevice(const CsvFileDevice&)            = delete;
    CsvFileDevice& operator=(const CsvFileDevice&) = delete;

    /// Create or truncate kCsvPath and open it for writing. False when the file
    /// cannot be opened at all: the export has not started, nothing is removed.
    bool open();

    /// Append one chunk at the cursor. False on a short or failed write; the
    /// chunk is never partially accepted.
    bool write(const char* data, std::size_t len) override;

    /// Finish the file. True only when every chunk landed and the close
    /// succeeded, so a caller can treat false as "the export failed".
    bool close();

    /// Close and remove the file: a failed export must not look complete.
    /// A no-op when open() never succeeded, so a pre-existing export survives an
    /// export that could not even start.
    void discard();

private:
    /// Create kCsvPath's directory part when it has one. SharedData exists on the
    /// watch but is not always there on a fresh volume, and a path whose parent is
    /// missing fails at open() with the same false as "no such file".
    void ensureDirectory() const;

    SDK::Interface::IFileSystem&           mFs;
    std::unique_ptr<SDK::Interface::IFile> mFile;
    bool                                   mOpened;
    bool                                   mOk;
};

}  // namespace brush

#endif  // BRUSH_CSVFILEDEVICE_HPP
