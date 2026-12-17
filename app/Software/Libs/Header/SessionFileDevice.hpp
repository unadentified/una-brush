/**
 ******************************************************************************
 * @file    SessionFileDevice.hpp
 * @brief   The device side of the store's storage seam: SessionFile over
 *          SDK::Interface::IFileSystem.
 *
 * This is the only header in Libs besides Service.hpp that includes an SDK
 * header. Keeping it separate is what lets the host suites compile Session.cpp
 * on its own, with no SDK and no toolchain.
 ******************************************************************************
 */

#ifndef BRUSH_SESSIONFILEDEVICE_HPP
#define BRUSH_SESSIONFILEDEVICE_HPP

#include <cstddef>

#include "SDK/Interfaces/IFileSystem.hpp"

#include "Session.hpp"

namespace brush
{

class SessionFileDevice : public SessionFile
{
public:
    explicit SessionFileDevice(SDK::Interface::IFileSystem& fs);

    bool        readAll(char* out, std::size_t cap, std::size_t& len) override;
    bool        writeAll(const char* data, std::size_t len) override;

private:
    /// Create the directory part of kSessionsPath when it has one. Today's path
    /// has none, so this is a no-op; it is here so moving the file into a
    /// subdirectory later cannot silently fail to write.
    void ensureDirectory() const;

    SDK::Interface::IFileSystem& mFs;
};

}  // namespace brush

#endif  // BRUSH_SESSIONFILEDEVICE_HPP
