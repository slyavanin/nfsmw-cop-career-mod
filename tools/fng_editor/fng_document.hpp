#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace cpa::tools::fng
{

struct SProperty
{
    std::uint16_t nTag = 0;
    std::size_t nHeaderOffset = 0;
    std::size_t nDataOffset = 0;
    std::uint16_t nSize = 0;
};

struct SObject
{
    std::size_t nWrapperOffset = 0;
    std::size_t nWrapperSize = 0;
    std::size_t nObjectDataOffset = 0;
    std::size_t nObjectDataSize = 0;
    std::uint32_t nType = 0;
    std::uint32_t nNameHash = 0;
    std::uint32_t nObjectId = 0;
    std::uint32_t nParentId = 0;
    bool bHasParent = false;
    std::wstring wszText;
    std::vector<SProperty> properties;
};

class CDocument final
{
public:
    bool Load(
        const std::filesystem::path& path,
        std::string& error);
    bool LoadBytes(
        std::vector<std::uint8_t> bytes,
        std::string& error);
    bool Save(
        const std::filesystem::path& path,
        bool bCreateBackup,
        std::string& error) const;

    bool Parse(std::string& error);
    bool Validate(std::string& error) const;

    const std::filesystem::path& Path() const { return m_path; }
    const std::vector<std::uint8_t>& Bytes() const { return m_bytes; }
    const std::vector<SObject>& Objects() const { return m_objects; }
    const std::vector<std::string>& ResourceNames() const
    {
        return m_resourceNames;
    }

    bool SetText(
        std::size_t nObject,
        const std::wstring& text,
        std::string& error);
    bool SetPropertyU32(
        std::size_t nObject,
        std::uint16_t nTag,
        std::uint32_t nValue,
        std::string& error);
    bool SetPropertyU32At(
        std::size_t nObject,
        std::uint16_t nTag,
        std::size_t nElement,
        std::uint32_t nValue,
        std::string& error);
    bool SetPropertyFloat(
        std::size_t nObject,
        std::uint16_t nTag,
        std::size_t nElement,
        float fValue,
        std::string& error);
    bool SetNameHash(
        std::size_t nObject,
        std::uint32_t nHash,
        std::string& error);
    bool SetParentId(
        std::size_t nObject,
        std::uint32_t nParent,
        std::string& error);
    bool CloneObject(
        std::size_t nObject,
        std::uint32_t nNewHash,
        std::uint32_t nNewParent,
        std::size_t& nCreatedObject,
        std::string& error);
    bool DeleteObject(
        std::size_t nObject,
        std::string& error);

    const SProperty* FindProperty(
        std::size_t nObject,
        std::uint16_t nTag) const;
    bool ReadPropertyU32(
        std::size_t nObject,
        std::uint16_t nTag,
        std::size_t nElement,
        std::uint32_t& nValue) const;
    bool ReadPropertyFloat(
        std::size_t nObject,
        std::uint16_t nTag,
        std::size_t nElement,
        float& fValue) const;

    static std::uint16_t Tag(char a, char b)
    {
        return static_cast<std::uint16_t>(
            static_cast<unsigned char>(a) |
            (static_cast<unsigned char>(b) << 8u));
    }
    static std::string TagName(std::uint16_t nTag);
    static std::uint32_t HashName(const std::string& name);

private:
    bool ReplacePropertyPayload(
        std::size_t nObject,
        std::uint16_t nTag,
        const std::vector<std::uint8_t>& payload,
        std::string& error);
    bool AdjustAncestorSizes(
        const SObject& object,
        std::int64_t nDelta,
        std::string& error);
    std::filesystem::path m_path;
    std::vector<std::uint8_t> m_bytes;
    std::vector<SObject> m_objects;
    std::vector<std::string> m_resourceNames;
    std::size_t m_nFEngOffset = 0;
    std::size_t m_nObjectTableOffset = 0;
};

} // namespace cpa::tools::fng
