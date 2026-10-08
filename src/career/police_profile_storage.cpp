#include "career/police_profile_storage.hpp"
#include "career/police_profile_codec.hpp"
#include "career/career_constants.hpp"
#include "platform/save_game_file.hpp"
#include <cstring>

namespace cpa::career
{
namespace
{
constexpr char kSidecarSuffix[] = ".CopPlayerAllyPolice";
} // namespace

bool PoliceProfileStorage::BuildSidecarPath(const char* szNativePath, char* szSidecarPath, std::size_t nSidecarPathSize)
{
    if (!szNativePath || !szSidecarPath || nSidecarPathSize == 0u)
    {
        return false;
    }
    const std::size_t nNativeLength = std::strlen(szNativePath);
    constexpr std::size_t nSuffixLength = sizeof(kSidecarSuffix) - 1u;
    if (nNativeLength + nSuffixLength + 1u > nSidecarPathSize)
    {
        return false;
    }
    std::memcpy(szSidecarPath, szNativePath, nNativeLength);
    std::memcpy(szSidecarPath + nNativeLength, kSidecarSuffix, nSuffixLength + 1u);
    return true;
}

bool PoliceProfileStorage::ReadSidecar(
    const char* szNativePath,
    const SNativeFingerprint& fingerprint,
    SState& state,
    CPoliceCareerProfile::TLog log
)
{
    char szSidecarPath[MAX_PATH]{};
    if (!BuildSidecarPath(szNativePath, szSidecarPath, sizeof(szSidecarPath)))
    {
        return false;
    }
    PoliceProfileCodec::Buffer encoded{};
    std::size_t nFileSize = 0;
    if (!SaveGameFile::Read(szSidecarPath, encoded.data(), encoded.size(), nFileSize))
    {
        return false;
    }

    const char* migration = nullptr;
    if (!PoliceProfileCodec::Decode(
        encoded.data(),
        nFileSize,
        fingerprint.nIdentity,
        fingerprint.nFileSize,
        state,
        migration
    ))
    {
        return false;
    }
    if (log && migration)
    {
        log(migration);
    }
    return true;
}

bool PoliceProfileStorage::WriteSidecar(
    const char* szNativePath,
    const SNativeFingerprint& fingerprint,
    const SState& state
)
{
    char szSidecarPath[MAX_PATH]{};
    if (!BuildSidecarPath(szNativePath, szSidecarPath, sizeof(szSidecarPath)))
    {
        return false;
    }

    PoliceProfileCodec::Buffer encoded{};
    if (!PoliceProfileCodec::Encode(fingerprint.nIdentity, fingerprint.nFileSize, state, encoded))
    {
        return false;
    }

    return SaveGameFile::Replace(szSidecarPath, encoded.data(), encoded.size());
}

bool PoliceProfileStorage::FingerprintNativeFile(const char* szNativePath, SNativeFingerprint& fingerprint)
{
    HANDLE hFile = CreateFileA(
        szNativePath,
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (hFile == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    LARGE_INTEGER nSize{};
    const bool bRead = GetFileSizeEx(hFile, &nSize) != FALSE && nSize.QuadPart >= kMinimumNativeProfileSize && nSize.
                       QuadPart <= kMaximumNativeProfileSize;
    CloseHandle(hFile);
    if (!bRead)
    {
        return false;
    }

    std::uint64_t nHash = 1469598103934665603ull;
    const auto mix = [&nHash](const std::uint8_t* p, std::size_t n)
    {
        for (std::size_t i = 0u; i < n; ++i)
        {
            nHash ^= p[i];
            nHash *= 1099511628211ull;
        }
    };
    // The save header contains checksums and mutable campaign state. Hashing
    // it would invalidate the sidecar after the very next stock save. The
    // stable identity is the adjacent native profile name plus its fixed
    // serializer size; the path is already constrained to NAME\\NAME.
    const char* const szProfileName = NativeProfileFiles::GetFileName(szNativePath);
    for (const char* p = szProfileName; p && *p; ++p)
    {
        const unsigned char nCharacter = static_cast<unsigned char>(*p);
        const std::uint8_t nUpper = static_cast<std::uint8_t>(nCharacter >= 'a' && nCharacter <= 'z'
                                                                  ? nCharacter - ('a' - 'A')
                                                                  : nCharacter);
        mix(&nUpper, 1u);
    }
    const std::uint32_t nFileSize = static_cast<std::uint32_t>(nSize.QuadPart);
    mix(reinterpret_cast<const std::uint8_t*>(&nFileSize), sizeof(nFileSize));
    fingerprint.nIdentity = nHash;
    fingerprint.nFileSize = nFileSize;
    return true;
}
} // namespace cpa::career
