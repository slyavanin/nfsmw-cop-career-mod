#include "fng_document.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <limits>
#include <system_error>

namespace cpa::tools::fng
{
namespace
{
constexpr std::uint32_t kFEngFiles = 0x00030203u;
constexpr std::uint32_t kFngCompress = 0x00030210u;
constexpr std::uint32_t kFEngContainer = 0xE76E4546u;
constexpr std::uint32_t kObjectTable = 0xCC6A624Fu;
constexpr std::uint32_t kObjectWrapper = 0xEA624F46u;
constexpr std::uint32_t kObjectData = 0x446A624Fu;
constexpr std::uint32_t kResourceNames = 0x6D4E7352u; // RsNm

bool RangeFits(std::size_t nOffset, std::size_t nSize, std::size_t nTotal)
{
    return nOffset <= nTotal && nSize <= nTotal - nOffset;
}

std::uint16_t ReadU16(const std::vector<std::uint8_t>& bytes, std::size_t nOffset)
{
    return static_cast<std::uint16_t>(bytes[nOffset] | (static_cast<std::uint16_t>(bytes[nOffset + 1u]) << 8u));
}

std::uint32_t ReadU32(const std::vector<std::uint8_t>& bytes, std::size_t nOffset)
{
    return static_cast<std::uint32_t>(bytes[nOffset]) | (static_cast<std::uint32_t>(bytes[nOffset + 1u]) << 8u) | (
               static_cast<std::uint32_t>(bytes[nOffset + 2u]) << 16u) | (
               static_cast<std::uint32_t>(bytes[nOffset + 3u]) << 24u);
}

void WriteU16(std::vector<std::uint8_t>& bytes, std::size_t nOffset, std::uint16_t nValue)
{
    bytes[nOffset] = static_cast<std::uint8_t>(nValue);
    bytes[nOffset + 1u] = static_cast<std::uint8_t>(nValue >> 8u);
}

void WriteU32(std::vector<std::uint8_t>& bytes, std::size_t nOffset, std::uint32_t nValue)
{
    bytes[nOffset] = static_cast<std::uint8_t>(nValue);
    bytes[nOffset + 1u] = static_cast<std::uint8_t>(nValue >> 8u);
    bytes[nOffset + 2u] = static_cast<std::uint8_t>(nValue >> 16u);
    bytes[nOffset + 3u] = static_cast<std::uint8_t>(nValue >> 24u);
}

bool AddToU32(std::vector<std::uint8_t>& bytes, std::size_t nOffset, std::int64_t nDelta)
{
    if (!RangeFits(nOffset, 4u, bytes.size()))
    {
        return false;
    }
    const std::int64_t nCurrent = ReadU32(bytes, nOffset);
    const std::int64_t nNext = nCurrent + nDelta;
    if (nNext < 0 || nNext > std::numeric_limits<std::uint32_t>::max())
    {
        return false;
    }
    WriteU32(bytes, nOffset, static_cast<std::uint32_t>(nNext));
    return true;
}

std::wstring DecodeUtf16(const std::vector<std::uint8_t>& bytes, std::size_t nOffset, std::size_t nSize)
{
    std::wstring result;
    for (std::size_t i = 0; i + 1u < nSize; i += 2u)
    {
        const std::uint16_t code = ReadU16(bytes, nOffset + i);
        if (!code)
        {
            break;
        }
        result.push_back(static_cast<wchar_t>(code));
    }
    return result;
}

std::vector<std::uint8_t> EncodeUtf16(const std::wstring& text)
{
    std::vector<std::uint8_t> result;
    result.reserve((text.size() + 2u) * 2u);
    for (const wchar_t value : text)
    {
        const auto code = static_cast<std::uint16_t>(value);
        result.push_back(static_cast<std::uint8_t>(code));
        result.push_back(static_cast<std::uint8_t>(code >> 8u));
    }
    result.push_back(0u);
    result.push_back(0u);
    while ((result.size() & 3u) != 0u)
    {
        result.push_back(0u);
    }
    return result;
}
} // namespace

bool CDocument::Load(const std::filesystem::path& path, std::string& error)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
    {
        error = "cannot open input FNG";
        return false;
    }
    stream.seekg(0, std::ios::end);
    const std::streamoff nLength = stream.tellg();
    if (nLength < 0 || nLength > 128 * 1024 * 1024)
    {
        error = "invalid or excessively large FNG";
        return false;
    }
    stream.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(nLength));
    if (!bytes.empty())
    {
        stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    if (!stream && !bytes.empty())
    {
        error = "cannot read input FNG";
        return false;
    }
    if (!LoadBytes(std::move(bytes), error))
    {
        return false;
    }
    m_path = path;
    return true;
}

bool CDocument::LoadBytes(std::vector<std::uint8_t> bytes, std::string& error)
{
    m_path.clear();
    m_bytes = std::move(bytes);
    return Parse(error);
}

bool CDocument::Save(const std::filesystem::path& path, bool bCreateBackup, std::string& error) const
{
    if (!Validate(error))
    {
        return false;
    }
    std::error_code ec;
    if (bCreateBackup && std::filesystem::exists(path, ec))
    {
        auto backup = path;
        backup += L".bak";
        std::filesystem::copy_file(path, backup, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec)
        {
            error = "cannot create .bak file";
            return false;
        }
    }
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
    {
        error = "cannot open output FNG";
        return false;
    }
    stream.write(reinterpret_cast<const char*>(m_bytes.data()), static_cast<std::streamsize>(m_bytes.size()));
    if (!stream)
    {
        error = "cannot write output FNG";
        return false;
    }
    return true;
}

bool CDocument::Parse(std::string& error)
{
    m_objects.clear();
    m_resourceNames.clear();
    m_nFEngOffset = 0;
    m_nObjectTableOffset = 0;
    if (m_bytes.size() < 24u)
    {
        error = "FNG is too small";
        return false;
    }
    const std::uint32_t nRoot = ReadU32(m_bytes, 0u);
    if (nRoot != kFEngFiles && nRoot != kFngCompress)
    {
        error = "unsupported root bChunk id";
        return false;
    }
    if (static_cast<std::uint64_t>(ReadU32(m_bytes, 4u)) + 8u != m_bytes.size())
    {
        error = "root bChunk size does not match the file";
        return false;
    }

    for (std::size_t i = 8u; i + 8u <= m_bytes.size(); i += 4u)
    {
        if (ReadU32(m_bytes, i) == kFEngContainer)
        {
            const std::size_t nEnd = i + 8u + ReadU32(m_bytes, i + 4u);
            if (nEnd <= m_bytes.size())
            {
                m_nFEngOffset = i;
                break;
            }
        }
    }
    if (!m_nFEngOffset)
    {
        error = "FEng container not found";
        return false;
    }
    const std::size_t nFEngEnd = m_nFEngOffset + 8u + ReadU32(m_bytes, m_nFEngOffset + 4u);
    for (std::size_t i = m_nFEngOffset + 8u; i + 8u <= nFEngEnd; i += 4u)
    {
        if (ReadU32(m_bytes, i) != kResourceNames)
        {
            continue;
        }
        const std::size_t nPayload = ReadU32(m_bytes, i + 4u);
        if (!RangeFits(i + 8u, nPayload, nFEngEnd))
        {
            continue;
        }
        const std::size_t nEnd = i + 8u + nPayload;
        std::size_t cursor = i + 8u;
        while (cursor < nEnd)
        {
            const std::size_t begin = cursor;
            while (cursor < nEnd && m_bytes[cursor])
            {
                ++cursor;
            }
            if (cursor > begin)
            {
                m_resourceNames.emplace_back(reinterpret_cast<const char*>(m_bytes.data() + begin), cursor - begin);
            }
            ++cursor;
        }
        break;
    }
    for (std::size_t i = m_nFEngOffset + 8u; i + 8u <= nFEngEnd; i += 4u)
    {
        if (ReadU32(m_bytes, i) != kObjectTable)
        {
            continue;
        }
        const std::size_t nEnd = i + 8u + ReadU32(m_bytes, i + 4u);
        if (nEnd <= nFEngEnd)
        {
            m_nObjectTableOffset = i;
            break;
        }
    }
    if (!m_nObjectTableOffset)
    {
        error = "Obj table not found";
        return false;
    }

    const std::size_t nTableEnd = m_nObjectTableOffset + 8u + ReadU32(m_bytes, m_nObjectTableOffset + 4u);
    std::size_t cursor = m_nObjectTableOffset + 8u;
    while (cursor + 8u <= nTableEnd)
    {
        const std::uint32_t nChunkId = ReadU32(m_bytes, cursor);
        const std::size_t nPayload = ReadU32(m_bytes, cursor + 4u);
        if (!RangeFits(cursor + 8u, nPayload, nTableEnd))
        {
            error = "invalid child bChunk in Obj table";
            return false;
        }
        const std::size_t nChunkEnd = cursor + 8u + nPayload;
        if (nChunkId == kObjectWrapper)
        {
            SObject object;
            object.nWrapperOffset = cursor;
            object.nWrapperSize = nPayload + 8u;
            std::size_t child = cursor + 8u;
            while (child + 8u <= nChunkEnd)
            {
                const std::uint32_t nChildId = ReadU32(m_bytes, child);
                const std::size_t nChildPayload = ReadU32(m_bytes, child + 4u);
                if (!RangeFits(child + 8u, nChildPayload, nChunkEnd))
                {
                    error = "invalid child bChunk in FOb";
                    return false;
                }
                if (nChildId == kObjectData)
                {
                    object.nObjectDataOffset = child;
                    object.nObjectDataSize = nChildPayload + 8u;
                    std::size_t property = child + 8u;
                    const std::size_t nObjectDataEnd = child + 8u + nChildPayload;
                    while (property + 4u <= nObjectDataEnd)
                    {
                        SProperty item;
                        item.nTag = ReadU16(m_bytes, property);
                        item.nSize = ReadU16(m_bytes, property + 2u);
                        item.nHeaderOffset = property;
                        item.nDataOffset = property + 4u;
                        if (!RangeFits(item.nDataOffset, item.nSize, nObjectDataEnd))
                        {
                            error = "invalid ObjD property";
                            return false;
                        }
                        object.properties.push_back(item);
                        if (item.nTag == Tag('O', 't') && item.nSize >= 4u)
                        {
                            object.nType = ReadU32(m_bytes, item.nDataOffset);
                        }
                        else if (item.nTag == Tag('O', 'h') && item.nSize >= 4u)
                        {
                            object.nNameHash = ReadU32(m_bytes, item.nDataOffset);
                        }
                        else if (item.nTag == Tag('O', 'P') && item.nSize >= 8u)
                        {
                            object.nObjectId = ReadU32(m_bytes, item.nDataOffset);
                            object.nNameHash = ReadU32(m_bytes, item.nDataOffset + 4u);
                        }
                        else if (item.nTag == Tag('P', 'A') && item.nSize >= 4u)
                        {
                            object.bHasParent = true;
                            object.nParentId = ReadU32(m_bytes, item.nDataOffset);
                        }
                        else if (item.nTag == Tag('S', 't'))
                        {
                            object.wszText = DecodeUtf16(m_bytes, item.nDataOffset, item.nSize);
                        }
                        property = item.nDataOffset + item.nSize;
                    }
                    if (property != nObjectDataEnd)
                    {
                        error = "ObjD property alignment mismatch";
                        return false;
                    }
                }
                child += 8u + nChildPayload;
            }
            if (!object.nObjectDataOffset)
            {
                error = "FOb has no ObjD child";
                return false;
            }
            m_objects.push_back(std::move(object));
        }
        cursor = nChunkEnd;
    }
    if (cursor != nTableEnd)
    {
        error = "Obj table child alignment mismatch";
        return false;
    }
    if (m_objects.empty())
    {
        error = "FNG contains no frontend objects";
        return false;
    }
    return Validate(error);
}

bool CDocument::Validate(std::string& error) const
{
    if (m_bytes.size() < 8u || static_cast<std::uint64_t>(ReadU32(m_bytes, 4u)) + 8u != m_bytes.size())
    {
        error = "root size validation failed";
        return false;
    }
    if (!m_nFEngOffset || !m_nObjectTableOffset || m_objects.empty())
    {
        error = "document has not been parsed";
        return false;
    }
    const std::size_t nFEngEnd = m_nFEngOffset + 8u + ReadU32(m_bytes, m_nFEngOffset + 4u);
    const std::size_t nTableEnd = m_nObjectTableOffset + 8u + ReadU32(m_bytes, m_nObjectTableOffset + 4u);
    if (nFEngEnd > m_bytes.size() || nTableEnd > nFEngEnd)
    {
        error = "nested container size validation failed";
        return false;
    }
    return true;
}

bool CDocument::SetText(std::size_t nObject, const std::wstring& text, std::string& error)
{
    return ReplacePropertyPayload(nObject, Tag('S', 't'), EncodeUtf16(text), error);
}

bool CDocument::SetPropertyU32(std::size_t nObject, std::uint16_t nTag, std::uint32_t nValue, std::string& error)
{
    return SetPropertyU32At(nObject, nTag, 0u, nValue, error);
}

bool CDocument::SetPropertyU32At(
    std::size_t nObject,
    std::uint16_t nTag,
    std::size_t nElement,
    std::uint32_t nValue,
    std::string& error
)
{
    if (nObject >= m_objects.size())
    {
        error = "object index is out of range";
        return false;
    }
    const auto* property = FindProperty(nObject, nTag);
    const std::size_t nByte = nElement * 4u;
    if (!property || nByte + 4u > property->nSize)
    {
        error = "property is missing or too small";
        return false;
    }
    WriteU32(m_bytes, property->nDataOffset + nByte, nValue);
    return Parse(error);
}

bool CDocument::SetPropertyFloat(
    std::size_t nObject,
    std::uint16_t nTag,
    std::size_t nElement,
    float fValue,
    std::string& error
)
{
    if (nObject >= m_objects.size())
    {
        error = "object index is out of range";
        return false;
    }
    const auto* property = FindProperty(nObject, nTag);
    const std::size_t nByte = nElement * 4u;
    if (!property || nByte + 4u > property->nSize)
    {
        error = "float element is missing";
        return false;
    }
    std::uint32_t nBits = 0;
    static_assert(sizeof(fValue) == sizeof(nBits));
    std::memcpy(&nBits, &fValue, sizeof(nBits));
    WriteU32(m_bytes, property->nDataOffset + nByte, nBits);
    return Parse(error);
}

bool CDocument::SetNameHash(std::size_t nObject, std::uint32_t nHash, std::string& error)
{
    if (nObject >= m_objects.size())
    {
        error = "object index is out of range";
        return false;
    }
    const auto* oh = FindProperty(nObject, Tag('O', 'h'));
    const auto* op = FindProperty(nObject, Tag('O', 'P'));
    if (!oh || oh->nSize < 4u || !op || op->nSize < 8u)
    {
        error = "object has no editable hash fields";
        return false;
    }
    WriteU32(m_bytes, oh->nDataOffset, nHash);
    WriteU32(m_bytes, op->nDataOffset + 4u, nHash);
    return Parse(error);
}

bool CDocument::SetParentId(std::size_t nObject, std::uint32_t nParent, std::string& error)
{
    if (nObject >= m_objects.size())
    {
        error = "object index is out of range";
        return false;
    }
    const auto* pa = FindProperty(nObject, Tag('P', 'A'));
    if (!pa || pa->nSize < 4u)
    {
        error = "root object has no PA property";
        return false;
    }
    WriteU32(m_bytes, pa->nDataOffset, nParent);
    return Parse(error);
}

bool CDocument::CloneObject(
    std::size_t nObject,
    std::uint32_t nNewHash,
    std::uint32_t nNewParent,
    std::size_t& nCreatedObject,
    std::string& error
)
{
    if (nObject >= m_objects.size())
    {
        error = "object index is out of range";
        return false;
    }
    const SObject source = m_objects[nObject];
    std::uint32_t nNewId = 1u;
    for (const auto& object : m_objects)
    {
        nNewId = std::max(nNewId, object.nObjectId + 1u);
    }
    bool bHashUsed = true;
    while (bHashUsed)
    {
        bHashUsed = false;
        for (const auto& object : m_objects)
        {
            if (object.nNameHash != nNewHash)
            {
                continue;
            }
            ++nNewHash;
            bHashUsed = true;
            break;
        }
    }
    std::vector<std::uint8_t> copy(
        m_bytes.begin() + static_cast<std::ptrdiff_t>(source.nWrapperOffset),
        m_bytes.begin() + static_cast<std::ptrdiff_t>(source.nWrapperOffset + source.nWrapperSize)
    );
    const std::uint32_t nOldId = source.nObjectId;
    const std::uint32_t nOldHash = source.nNameHash;
    for (std::size_t i = 0; i + 4u <= copy.size(); ++i)
    {
        const std::uint32_t value = static_cast<std::uint32_t>(copy[i]) | (
                                        static_cast<std::uint32_t>(copy[i + 1u]) << 8u) | (
                                        static_cast<std::uint32_t>(copy[i + 2u]) << 16u) | (
                                        static_cast<std::uint32_t>(copy[i + 3u]) << 24u);
        if (value == nOldId)
        {
            WriteU32(copy, i, nNewId);
        }
        else if (value == nOldHash)
        {
            WriteU32(copy, i, nNewHash);
        }
    }
    const std::size_t nInsert = m_nObjectTableOffset + 8u + ReadU32(m_bytes, m_nObjectTableOffset + 4u);
    m_bytes.insert(m_bytes.begin() + static_cast<std::ptrdiff_t>(nInsert), copy.begin(), copy.end());
    if (!AddToU32(m_bytes, 4u, copy.size()) || !AddToU32(m_bytes, m_nFEngOffset + 4u, copy.size()) || !AddToU32(
            m_bytes,
            m_nObjectTableOffset + 4u,
            copy.size()
        ))
    {
        error = "container size overflow while cloning";
        return false;
    }
    if (!Parse(error))
    {
        return false;
    }
    nCreatedObject = m_objects.size() - 1u;
    if (m_objects[nCreatedObject].bHasParent && !SetParentId(nCreatedObject, nNewParent, error))
    {
        return false;
    }
    return true;
}

bool CDocument::DeleteObject(std::size_t nObject, std::string& error)
{
    if (nObject >= m_objects.size())
    {
        error = "object index is out of range";
        return false;
    }
    const SObject object = m_objects[nObject];
    m_bytes.erase(
        m_bytes.begin() + static_cast<std::ptrdiff_t>(object.nWrapperOffset),
        m_bytes.begin() + static_cast<std::ptrdiff_t>(object.nWrapperOffset + object.nWrapperSize)
    );
    const std::int64_t nDelta = -static_cast<std::int64_t>(object.nWrapperSize);
    if (!AddToU32(m_bytes, 4u, nDelta) || !AddToU32(m_bytes, m_nFEngOffset + 4u, nDelta) || !AddToU32(
            m_bytes,
            m_nObjectTableOffset + 4u,
            nDelta
        ))
    {
        error = "container size underflow while deleting";
        return false;
    }
    return Parse(error);
}

const SProperty* CDocument::FindProperty(std::size_t nObject, std::uint16_t nTag) const
{
    if (nObject >= m_objects.size())
    {
        return nullptr;
    }
    for (const auto& property : m_objects[nObject].properties)
    {
        if (property.nTag == nTag)
        {
            return &property;
        }
    }
    return nullptr;
}

bool CDocument::ReadPropertyU32(
    std::size_t nObject,
    std::uint16_t nTag,
    std::size_t nElement,
    std::uint32_t& nValue
) const
{
    const auto* property = FindProperty(nObject, nTag);
    const std::size_t nByte = nElement * 4u;
    if (!property || nByte + 4u > property->nSize)
    {
        return false;
    }
    nValue = ReadU32(m_bytes, property->nDataOffset + nByte);
    return true;
}

bool CDocument::ReadPropertyFloat(std::size_t nObject, std::uint16_t nTag, std::size_t nElement, float& fValue) const
{
    std::uint32_t nBits = 0;
    if (!ReadPropertyU32(nObject, nTag, nElement, nBits))
    {
        return false;
    }
    static_assert(sizeof(fValue) == sizeof(nBits));
    std::memcpy(&fValue, &nBits, sizeof(fValue));
    return true;
}

std::string CDocument::TagName(std::uint16_t nTag)
{
    std::string result(2u, ' ');
    result[0] = static_cast<char>(nTag & 0xFFu);
    result[1] = static_cast<char>(nTag >> 8u);
    return result;
}

std::uint32_t CDocument::HashName(const std::string& name)
{
    std::uint32_t hash = 0xFFFFFFFFu;
    for (unsigned char value : name)
    {
        if (value >= 'a' && value <= 'z')
        {
            value = static_cast<unsigned char>(value - 'a' + 'A');
        }
        hash = hash * 33u + value;
    }
    return hash;
}

bool CDocument::ReplacePropertyPayload(
    std::size_t nObject,
    std::uint16_t nTag,
    const std::vector<std::uint8_t>& payload,
    std::string& error
)
{
    if (nObject >= m_objects.size() || payload.size() > std::numeric_limits<std::uint16_t>::max())
    {
        error = "invalid property replacement";
        return false;
    }
    const SObject object = m_objects[nObject];
    const auto* found = FindProperty(nObject, nTag);
    if (!found)
    {
        error = "property does not exist on this object";
        return false;
    }
    const SProperty property = *found;
    const std::int64_t nDelta = static_cast<std::int64_t>(payload.size()) - property.nSize;
    m_bytes.erase(
        m_bytes.begin() + static_cast<std::ptrdiff_t>(property.nDataOffset),
        m_bytes.begin() + static_cast<std::ptrdiff_t>(property.nDataOffset + property.nSize)
    );
    m_bytes.insert(m_bytes.begin() + static_cast<std::ptrdiff_t>(property.nDataOffset), payload.begin(), payload.end());
    WriteU16(m_bytes, property.nHeaderOffset + 2u, static_cast<std::uint16_t>(payload.size()));
    if (!AdjustAncestorSizes(object, nDelta, error))
    {
        return false;
    }
    return Parse(error);
}

bool CDocument::AdjustAncestorSizes(const SObject& object, std::int64_t nDelta, std::string& error)
{
    if (!nDelta)
    {
        return true;
    }
    const std::size_t offsets[] = {
        4u,
        m_nFEngOffset + 4u,
        m_nObjectTableOffset + 4u,
        object.nWrapperOffset + 4u,
        object.nObjectDataOffset + 4u
    };
    for (const std::size_t nOffset : offsets)
    {
        if (!AddToU32(m_bytes, nOffset, nDelta))
        {
            error = "container size overflow";
            return false;
        }
    }
    return true;
}
} // namespace cpa::tools::fng
