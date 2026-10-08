#include "career/native_profile_files.hpp"
#include <cstring>

namespace cpa::career
{
namespace
{
bool IsSamePath(const char* pLeft, const char* pRight)
{
    return pLeft && pRight && lstrcmpiA(pLeft, pRight) == 0;
}

bool CopyParentPath(const char* szPath, char* szParent, std::size_t nParentSize)
{
    if (!szPath || !szParent || nParentSize == 0u)
    {
        return false;
    }
    const std::size_t nLength = std::strlen(szPath);
    if (nLength == 0u || nLength >= nParentSize)
    {
        return false;
    }
    std::memcpy(szParent, szPath, nLength + 1u);
    char* pEnd = szParent + nLength;
    while (pEnd > szParent && (pEnd[-1] == '\\' || pEnd[-1] == '/'))
    {
        *--pEnd = '\0';
    }
    while (pEnd > szParent && pEnd[-1] != '\\' && pEnd[-1] != '/')
    {
        --pEnd;
    }
    if (pEnd == szParent)
    {
        return false;
    }
    while (pEnd > szParent && (pEnd[-1] == '\\' || pEnd[-1] == '/'))
    {
        --pEnd;
    }
    *pEnd = '\0';
    return pEnd > szParent;
}
} // namespace

const char* NativeProfileFiles::GetFileName(const char* szPath)
{
    if (!szPath)
    {
        return nullptr;
    }
    const char* pPart = szPath;
    for (const char* p = szPath; *p; ++p)
    {
        if (*p == '\\' || *p == '/')
        {
            pPart = p + 1;
        }
    }
    return pPart;
}

bool NativeProfileFiles::IsNativeProfilePath(const char* szPath)
{
    if (!szPath || szPath[0] == '\0')
    {
        return false;
    }
    const char* const szFile = GetFileName(szPath);
    if (!szFile || szFile[0] == '\0' || std::strchr(szFile, '.') != nullptr)
    {
        return false;
    }

    char szParent[MAX_PATH]{};
    char szGrandParent[MAX_PATH]{};
    if (!CopyParentPath(szPath, szParent, sizeof(szParent)) || !CopyParentPath(
            szParent,
            szGrandParent,
            sizeof(szGrandParent)
        ))
    {
        return false;
    }
    const char* const szProfileDirectory = GetFileName(szParent);
    const char* const szSaveDirectory = GetFileName(szGrandParent);
    return szProfileDirectory && szSaveDirectory && lstrcmpiA(szFile, szProfileDirectory) == 0 && lstrcmpiA(
               szSaveDirectory,
               "NFS Most Wanted"
           ) == 0;
}

void NativeProfileFiles::TrackFile(HANDLE hFile, const char* szPath, DWORD nDesiredAccess)
{
    EnterCriticalSection(&m_lock);
    STrackedFile* pSlot = nullptr;
    for (auto& tracked : m_trackedFiles)
    {
        if (tracked.hFile == hFile)
        {
            pSlot = &tracked;
            break;
        }
        if (!pSlot && tracked.hFile == INVALID_HANDLE_VALUE)
        {
            pSlot = &tracked;
        }
    }
    if (pSlot)
    {
        pSlot->hFile = hFile;
        pSlot->nDesiredAccess = nDesiredAccess;
        lstrcpynA(pSlot->szPath, szPath, sizeof(pSlot->szPath));
    }
    LeaveCriticalSection(&m_lock);
}

bool NativeProfileFiles::TakeTrackedFile(HANDLE hFile, STrackedFile& tracked)
{
    bool bFound = false;
    EnterCriticalSection(&m_lock);
    for (auto& candidate : m_trackedFiles)
    {
        if (candidate.hFile == hFile)
        {
            tracked = candidate;
            candidate = {};
            candidate.hFile = INVALID_HANDLE_VALUE;
            bFound = true;
            break;
        }
    }
    LeaveCriticalSection(&m_lock);
    return bFound;
}

void NativeProfileFiles::RememberNativeProfilePath(const char* szNativePath)
{
    if (!IsNativeProfilePath(szNativePath))
    {
        return;
    }
    EnterCriticalSection(&m_lock);
    std::array<char, MAX_PATH>* pEmpty = nullptr;
    for (auto& path : m_observedProfilePaths)
    {
        if (path[0] != '\0' && IsSamePath(path.data(), szNativePath))
        {
            LeaveCriticalSection(&m_lock);
            return;
        }
        if (!pEmpty && path[0] == '\0')
        {
            pEmpty = &path;
        }
    }
    if (pEmpty)
    {
        lstrcpynA(pEmpty->data(), szNativePath, static_cast<int>(pEmpty->size()));
    }
    LeaveCriticalSection(&m_lock);
}

bool NativeProfileFiles::FindObservedProfilePath(
    const char* szProfileName,
    char* szNativePath,
    std::size_t nNativePathSize
) const
{
    if (!szProfileName || !szNativePath || nNativePathSize == 0u)
    {
        return false;
    }
    bool bFound = false;
    EnterCriticalSection(&m_lock);
    for (const auto& path : m_observedProfilePaths)
    {
        if (path[0] != '\0' && lstrcmpiA(GetFileName(path.data()), szProfileName) == 0)
        {
            lstrcpynA(szNativePath, path.data(), static_cast<int>(nNativePathSize));
            bFound = true;
            break;
        }
    }
    LeaveCriticalSection(&m_lock);
    return bFound;
}

bool NativeProfileFiles::DiscoverNativeProfilePath(
    const char* szProfileName,
    char* szNativePath,
    std::size_t nNativePathSize
)
{
    if (!szProfileName || szProfileName[0] == '\0' || !szNativePath || nNativePathSize == 0u)
    {
        return false;
    }
    char szUserProfile[MAX_PATH]{};
    const DWORD nUserProfileLength = GetEnvironmentVariableA("USERPROFILE", szUserProfile, sizeof(szUserProfile));
    if (nUserProfileLength == 0u || nUserProfileLength >= sizeof(szUserProfile))
    {
        return false;
    }
    constexpr const char* kDocumentDirectories[] = {"Documents", "My Documents"};
    for (const char* szDocuments : kDocumentDirectories)
    {
        const std::size_t nRequired = std::strlen(szUserProfile) + std::strlen(szDocuments) + (
                                          kHexDigitsPerProfileNameByte * std::strlen(szProfileName)) + sizeof(
                                          "\\\\NFS Most Wanted\\\\");
        if (nRequired > nNativePathSize)
        {
            continue;
        }
        lstrcpynA(szNativePath, szUserProfile, static_cast<int>(nNativePathSize));
        lstrcatA(szNativePath, "\\");
        lstrcatA(szNativePath, szDocuments);
        lstrcatA(szNativePath, "\\NFS Most Wanted\\");
        lstrcatA(szNativePath, szProfileName);
        lstrcatA(szNativePath, "\\");
        lstrcatA(szNativePath, szProfileName);
        const DWORD nAttributes = GetFileAttributesA(szNativePath);
        if (nAttributes != INVALID_FILE_ATTRIBUTES && (nAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0u &&
            IsNativeProfilePath(szNativePath))
        {
            return true;
        }
    }
    szNativePath[0] = '\0';
    return false;
}
} // namespace cpa::career
