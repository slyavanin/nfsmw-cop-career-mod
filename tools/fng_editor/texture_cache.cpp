#include "texture_cache.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <limits>
#include <vector>

namespace cpa::tools::fng
{
namespace
{
std::uint32_t ReadU32(const std::vector<std::uint8_t>& data, std::size_t offset)
{
    return static_cast<std::uint32_t>(data[offset]) | (static_cast<std::uint32_t>(data[offset + 1u]) << 8u) | (
               static_cast<std::uint32_t>(data[offset + 2u]) << 16u) | (
               static_cast<std::uint32_t>(data[offset + 3u]) << 24u);
}

std::uint16_t ReadU16(const std::uint8_t* data)
{
    return static_cast<std::uint16_t>(data[0]) | (static_cast<std::uint16_t>(data[1]) << 8u);
}

std::array<std::uint8_t, 4> Color565(std::uint16_t value)
{
    return {
        static_cast<std::uint8_t>(((value >> 11u) & 31u) * 255u / 31u),
        static_cast<std::uint8_t>(((value >> 5u) & 63u) * 255u / 63u),
        static_cast<std::uint8_t>((value & 31u) * 255u / 31u),
        255u
    };
}

void StorePixel(
    std::vector<std::uint8_t>& pixels,
    int width,
    int height,
    int x,
    int y,
    const std::array<std::uint8_t, 4>& rgba
)
{
    if (x < 0 || y < 0 || x >= width || y >= height)
    {
        return;
    }
    const std::size_t offset = (static_cast<std::size_t>(y) * width + x) * 4u;
    const std::uint32_t alpha = rgba[3];
    pixels[offset + 0u] = static_cast<std::uint8_t>(rgba[2] * alpha / 255u);
    pixels[offset + 1u] = static_cast<std::uint8_t>(rgba[1] * alpha / 255u);
    pixels[offset + 2u] = static_cast<std::uint8_t>(rgba[0] * alpha / 255u);
    pixels[offset + 3u] = rgba[3];
}

void DecodeColorBlock(const std::uint8_t* block, bool dxt1, std::array<std::array<std::uint8_t, 4>, 4>& colors)
{
    const std::uint16_t first = ReadU16(block);
    const std::uint16_t second = ReadU16(block + 2u);
    colors[0] = Color565(first);
    colors[1] = Color565(second);
    if (!dxt1 || first > second)
    {
        for (int channel = 0; channel < 3; ++channel)
        {
            colors[2][channel] = static_cast<std::uint8_t>((2u * colors[0][channel] + colors[1][channel]) / 3u);
            colors[3][channel] = static_cast<std::uint8_t>((colors[0][channel] + 2u * colors[1][channel]) / 3u);
        }
        colors[2][3] = colors[3][3] = 255u;
    }
    else
    {
        for (int channel = 0; channel < 3; ++channel)
        {
            colors[2][channel] = static_cast<std::uint8_t>((colors[0][channel] + colors[1][channel]) / 2u);
        }
        colors[2][3] = 255u;
        colors[3] = {0u, 0u, 0u, 0u};
    }
}

bool DecodeDds(const std::vector<std::uint8_t>& data, int& width, int& height, std::vector<std::uint8_t>& pixels)
{
    constexpr std::uint32_t dds = 0x20534444u;
    constexpr std::uint32_t dxt1 = 0x31545844u;
    constexpr std::uint32_t dxt3 = 0x33545844u;
    constexpr std::uint32_t dxt5 = 0x35545844u;
    if (data.size() < 128u || ReadU32(data, 0u) != dds)
    {
        return false;
    }
    height = static_cast<int>(ReadU32(data, 12u));
    width = static_cast<int>(ReadU32(data, 16u));
    const std::uint32_t fourCc = ReadU32(data, 84u);
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192)
    {
        return false;
    }
    if (fourCc == 0u && ReadU32(data, 88u) == 32u && ReadU32(data, 92u) == 0x00FF0000u && ReadU32(data, 96u) ==
        0x0000FF00u && ReadU32(data, 100u) == 0x000000FFu)
    {
        const std::size_t required = 128u + static_cast<std::size_t>(width) * height * 4u;
        if (required > data.size())
        {
            return false;
        }
        pixels.assign(static_cast<std::size_t>(width) * height * 4u, 0u);
        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                const std::size_t source = 128u + (static_cast<std::size_t>(y) * width + x) * 4u;
                StorePixel(
                    pixels,
                    width,
                    height,
                    x,
                    y,
                    {data[source + 2u], data[source + 1u], data[source], data[source + 3u]}
                );
            }
        }
        return true;
    }
    if (fourCc != dxt1 && fourCc != dxt3 && fourCc != dxt5)
    {
        return false;
    }
    const std::size_t blockBytes = fourCc == dxt1 ? 8u : 16u;
    const int blocksWide = (width + 3) / 4;
    const int blocksHigh = (height + 3) / 4;
    const std::size_t required = 128u + static_cast<std::size_t>(blocksWide) * blocksHigh * blockBytes;
    if (required > data.size())
    {
        return false;
    }
    pixels.assign(static_cast<std::size_t>(width) * height * 4u, 0u);
    std::size_t offset = 128u;
    for (int blockY = 0; blockY < blocksHigh; ++blockY)
    {
        for (int blockX = 0; blockX < blocksWide; ++blockX)
        {
            const std::uint8_t* block = data.data() + offset;
            std::array<std::uint8_t, 16> alpha{};
            const std::uint8_t* colorBlock = block;
            if (fourCc == dxt3)
            {
                for (int pixel = 0; pixel < 16; ++pixel)
                {
                    const std::uint8_t nibble = static_cast<std::uint8_t>(
                        (block[pixel / 2] >> ((pixel & 1) * 4)) & 0x0Fu);
                    alpha[pixel] = static_cast<std::uint8_t>(nibble * 17u);
                }
                colorBlock += 8;
            }
            else if (fourCc == dxt5)
            {
                std::array<std::uint8_t, 8> table{};
                table[0] = block[0];
                table[1] = block[1];
                if (table[0] > table[1])
                {
                    for (int i = 1; i <= 6; ++i)
                    {
                        table[i + 1] = static_cast<std::uint8_t>(((7 - i) * table[0] + i * table[1]) / 7);
                    }
                }
                else
                {
                    for (int i = 1; i <= 4; ++i)
                    {
                        table[i + 1] = static_cast<std::uint8_t>(((5 - i) * table[0] + i * table[1]) / 5);
                    }
                    table[6] = 0u;
                    table[7] = 255u;
                }
                std::uint64_t bits = 0;
                for (int i = 0; i < 6; ++i)
                {
                    bits |= static_cast<std::uint64_t>(block[2 + i]) << (i * 8);
                }
                for (int pixel = 0; pixel < 16; ++pixel)
                {
                    alpha[pixel] = table[(bits >> (pixel * 3)) & 7u];
                }
                colorBlock += 8;
            }
            else
            {
                alpha.fill(255u);
            }
            std::array<std::array<std::uint8_t, 4>, 4> colors{};
            DecodeColorBlock(colorBlock, fourCc == dxt1, colors);
            const std::uint32_t indices = static_cast<std::uint32_t>(colorBlock[4]) | (
                                              static_cast<std::uint32_t>(colorBlock[5]) << 8u) | (
                                              static_cast<std::uint32_t>(colorBlock[6]) << 16u) | (
                                              static_cast<std::uint32_t>(colorBlock[7]) << 24u);
            for (int pixel = 0; pixel < 16; ++pixel)
            {
                auto color = colors[(indices >> (pixel * 2)) & 3u];
                if (fourCc != dxt1)
                {
                    color[3] = alpha[pixel];
                }
                StorePixel(pixels, width, height, blockX * 4 + pixel % 4, blockY * 4 + pixel / 4, color);
            }
            offset += blockBytes;
        }
    }
    return true;
}
} // namespace

CTextureCache::~CTextureCache()
{
    Clear();
}

bool CTextureCache::LoadDirectory(const std::filesystem::path& directory, std::string& error)
{
    Clear();
    std::error_code ec;
    if (!std::filesystem::is_directory(directory, ec))
    {
        error = "texture directory does not exist";
        return false;
    }
    for (const auto& entry : std::filesystem::directory_iterator(directory, ec))
    {
        if (ec)
        {
            break;
        }
        if (!entry.is_regular_file() || entry.path().extension().wstring() != L".dds")
        {
            continue;
        }
        const std::wstring name = entry.path().filename().wstring();
        if (name.size() < 8u)
        {
            continue;
        }
        const std::wstring prefix = name.substr(0u, 8u);
        wchar_t* end = nullptr;
        const unsigned long value = std::wcstoul(prefix.c_str(), &end, 16);
        if (!end || *end || value > std::numeric_limits<std::uint32_t>::max())
        {
            continue;
        }
        m_files[static_cast<std::uint32_t>(value)] = entry.path();
    }
    if (ec)
    {
        error = "cannot enumerate texture directory";
        Clear();
        return false;
    }
    if (m_files.empty())
    {
        error = "no HASH_name.dds files found";
        return false;
    }
    m_directory = directory;
    return true;
}

bool CTextureCache::Draw(HDC destination, std::uint32_t hash, const RECT& bounds, std::uint8_t opacity)
{
    auto [it, inserted] = m_bitmaps.try_emplace(hash);
    (void)inserted;
    SBitmap& bitmap = it->second;
    if (!bitmap.bAttempted && !Decode(hash, bitmap))
    {
        return false;
    }
    if (!bitmap.hBitmap)
    {
        return false;
    }
    HDC source = CreateCompatibleDC(destination);
    HGDIOBJ old = SelectObject(source, bitmap.hBitmap);
    BLENDFUNCTION blend{AC_SRC_OVER, 0u, opacity, AC_SRC_ALPHA};
    const BOOL drawn = AlphaBlend(
        destination,
        bounds.left,
        bounds.top,
        bounds.right - bounds.left,
        bounds.bottom - bounds.top,
        source,
        0,
        0,
        bitmap.nWidth,
        bitmap.nHeight,
        blend
    );
    SelectObject(source, old);
    DeleteDC(source);
    return drawn != FALSE;
}

void CTextureCache::Clear()
{
    for (auto& [hash, bitmap] : m_bitmaps)
    {
        (void)hash;
        if (bitmap.hBitmap)
        {
            DeleteObject(bitmap.hBitmap);
        }
    }
    m_bitmaps.clear();
    m_files.clear();
    m_directory.clear();
}

bool CTextureCache::Decode(std::uint32_t hash, SBitmap& result)
{
    result.bAttempted = true;
    const auto found = m_files.find(hash);
    if (found == m_files.end())
    {
        return false;
    }
    std::ifstream stream(found->second, std::ios::binary);
    if (!stream)
    {
        return false;
    }
    stream.seekg(0, std::ios::end);
    const std::streamoff length = stream.tellg();
    if (length <= 0 || length > 128 * 1024 * 1024)
    {
        return false;
    }
    stream.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> data(static_cast<std::size_t>(length));
    stream.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(length));
    int width = 0, height = 0;
    std::vector<std::uint8_t> pixels;
    if (!stream || !DecodeDds(data, width, height, pixels))
    {
        return false;
    }

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* target = nullptr;
    HDC screen = GetDC(nullptr);
    result.hBitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &target, nullptr, 0);
    ReleaseDC(nullptr, screen);
    if (!result.hBitmap || !target)
    {
        return false;
    }
    std::memcpy(target, pixels.data(), pixels.size());
    result.nWidth = width;
    result.nHeight = height;
    return true;
}
} // namespace cpa::tools::fng
