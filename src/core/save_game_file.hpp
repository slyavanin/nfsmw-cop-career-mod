#pragma once

#include <cstddef>

namespace cpa
{
// Byte transport only: formats, versions, checksums and migrations belong to
// the codec. Callers serialize concurrent access to the same destination path.
class SaveGameFile final
{
public:
    // Reads one complete nonempty file within capacity. size is zero on error;
    // the caller must discard buffer contents unless this returns true.
    static bool Read(const char* path, void* buffer, std::size_t capacity, std::size_t& size);

    // Write path.new, flush and close it, then replace path. On failure before
    // publication the existing destination is untouched and the temp is removed.
    static bool Replace(const char* path, const void* buffer, std::size_t size);
};
} // namespace cpa
