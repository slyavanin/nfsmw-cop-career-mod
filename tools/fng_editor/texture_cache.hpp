#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace cpa::tools::fng
{

class CTextureCache final
{
public:
    CTextureCache() = default;
    ~CTextureCache();
    CTextureCache(const CTextureCache&) = delete;
    CTextureCache& operator=(const CTextureCache&) = delete;

    bool LoadDirectory(
        const std::filesystem::path& directory,
        std::string& error);
    bool Draw(
        HDC destination,
        std::uint32_t hash,
        const RECT& bounds,
        std::uint8_t opacity = 255u);

    std::size_t Size() const { return m_files.size(); }
    const std::filesystem::path& Directory() const { return m_directory; }

private:
    struct SBitmap
    {
        HBITMAP hBitmap = nullptr;
        int nWidth = 0;
        int nHeight = 0;
        bool bAttempted = false;
    };

    void Clear();
    bool Decode(std::uint32_t hash, SBitmap& result);

    std::filesystem::path m_directory;
    std::unordered_map<std::uint32_t, std::filesystem::path> m_files;
    std::unordered_map<std::uint32_t, SBitmap> m_bitmaps;
};

} // namespace cpa::tools::fng
