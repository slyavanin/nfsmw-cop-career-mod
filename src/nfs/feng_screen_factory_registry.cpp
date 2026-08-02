#include "nfs/feng_screen_factory_registry.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{
namespace
{

constexpr std::size_t kNativeFactoryRecordSize = 8u;
constexpr std::size_t kNativeFactoryNameOffset = 0u;
constexpr std::size_t kNativeFactoryFunctionOffset = 4u;
constexpr std::size_t kMetadataFactoryRecordOffset = 0x28u;

constexpr std::uint32_t kUncompressedResourceChunk = 0x00030203u;
constexpr std::uint32_t kFEngChunkSignature = 0xE76E4546u;
constexpr std::uint32_t kPackageHeaderSignature = 0x64486B50u;
constexpr std::size_t kResourcePayloadOffset = 0x08u;
constexpr std::size_t kFEngSignatureOffset = 0x00u;
constexpr std::size_t kPackageSignatureOffset = 0x08u;
constexpr std::size_t kPackageVersionOffset = 0x10u;
constexpr std::size_t kPackageNameOffset = 0x28u;
constexpr std::uint32_t kMinimumPackageVersion = 0x00020000u;

} // namespace

CFEngScreenFactoryRegistry* CFEngScreenFactoryRegistry::s_pInstance = nullptr;

bool CFEngScreenFactoryRegistry::RegisterAlias(
    const SControllerAlias& descriptor)
{
    if (m_bInstalled || m_nAliasCount >= MaximumAliases ||
        !descriptor.szPackageName || descriptor.szPackageName[0] == '\0' ||
        !descriptor.szNativeControllerPackage ||
        descriptor.szNativeControllerPackage[0] == '\0')
    {
        return false;
    }
    for (std::uint32_t nAlias = 0u;
         nAlias < m_nAliasCount; ++nAlias)
    {
        if (lstrcmpiA(
                m_aliases[nAlias].descriptor.szPackageName,
                descriptor.szPackageName) == 0)
        {
            return false;
        }
    }
    auto& alias = m_aliases[m_nAliasCount++];
    alias.descriptor = descriptor;
    alias.record.szPackageName = descriptor.szPackageName;
    return true;
}

bool CFEngScreenFactoryRegistry::ResolveNativeFactories()
{
    auto* const pBegin = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::global::FEngScreenFactoryTableBegin));
    auto* const pEnd = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::global::FEngScreenFactoryTableEnd));
    if (!GameMemory::IsReadable(
            pBegin, static_cast<std::size_t>(pEnd - pBegin)))
    {
        return false;
    }

    for (std::uint32_t nAlias = 0u;
         nAlias < m_nAliasCount; ++nAlias)
    {
        auto& alias = m_aliases[nAlias];
        for (auto* pRecord = pBegin;
             pRecord < pEnd;
             pRecord += kNativeFactoryRecordSize)
        {
            const auto* const szName =
                *reinterpret_cast<const char* const*>(
                    pRecord + kNativeFactoryNameOffset);
            if (!GameMemory::IsReadable(szName, 1u) ||
                lstrcmpiA(
                    szName,
                    alias.descriptor.szNativeControllerPackage) != 0)
            {
                continue;
            }
            const auto pFactory =
                *reinterpret_cast<TScreenFactory const*>(
                    pRecord + kNativeFactoryFunctionOffset);
            if (!GameMemory::IsExecutableAddress(
                    reinterpret_cast<const void*>(pFactory)))
            {
                return false;
            }
            alias.pNativeFactory = pFactory;
            alias.record.pFactory = &CreateAliasedScreen;
            break;
        }
        if (!alias.pNativeFactory)
        {
            return false;
        }
    }
    return true;
}

bool CFEngScreenFactoryRegistry::Install(TLog pLog)
{
    if (m_bInstalled)
    {
        return s_pInstance == this;
    }
    if (m_nAliasCount == 0u)
    {
        return false;
    }
    m_pLog = pLog;
    if (!ResolveNativeFactories())
    {
        Log("custom FNG registry could not resolve a native controller");
        return false;
    }

    auto* const pTarget = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::function::AssociateFEngScreenFactory));
    constexpr std::size_t nStolenSize =
        sizeof(profile::kExpectedAssociateFEngScreenFactoryPrologue);
    if (!GameMemory::IsReadable(pTarget, nStolenSize) ||
        std::memcmp(
            pTarget,
            profile::kExpectedAssociateFEngScreenFactoryPrologue,
            nStolenSize) != 0)
    {
        Log("custom FNG registry signature mismatch");
        return false;
    }

    auto* const pTrampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, nStolenSize + 5u,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!pTrampoline)
    {
        return false;
    }
    std::memcpy(pTrampoline, pTarget, nStolenSize);
    CodePatcher::WriteRelativeJump(
        pTrampoline + nStolenSize,
        pTarget + nStolenSize);

    DWORD nOldProtection = 0u;
    if (!VirtualProtect(
            pTarget, nStolenSize,
            PAGE_EXECUTE_READWRITE,
            &nOldProtection))
    {
        VirtualFree(pTrampoline, 0, MEM_RELEASE);
        return false;
    }

    m_pTrampoline = pTrampoline;
    m_pAssociateFactory =
        reinterpret_cast<TAssociateFactory>(pTrampoline);
    s_pInstance = this;
    CodePatcher::WriteRelativeJump(
        pTarget,
        reinterpret_cast<const void*>(&AssociateFactory));
    for (std::size_t nByte = 5u;
         nByte < nStolenSize; ++nByte)
    {
        pTarget[nByte] = 0x90u;
    }
    DWORD nIgnored = 0u;
    VirtualProtect(
        pTarget, nStolenSize,
        nOldProtection, &nIgnored);
    FlushInstructionCache(
        GetCurrentProcess(), pTarget, nStolenSize);

    m_bInstalled = true;
    Log("custom FNG controller registry installed at the native resource parser");
    return true;
}

void* CPA_FASTCALL CFEngScreenFactoryRegistry::AssociateFactory(
    void* pMetadata, void*, void* pResourceChunk)
{
    return s_pInstance
        ? s_pInstance->OnAssociateFactory(
              pMetadata, pResourceChunk)
        : pMetadata;
}

void* CPA_CDECL CFEngScreenFactoryRegistry::CreateAliasedScreen(
    void* pConstructorData)
{
    return s_pInstance
        ? s_pInstance->OnCreateAliasedScreen(
              pConstructorData)
        : nullptr;
}

void* CFEngScreenFactoryRegistry::OnCreateAliasedScreen(
    void* pConstructorData)
{
    if (!GameMemory::IsReadable(
            pConstructorData, sizeof(const char*)))
    {
        return nullptr;
    }
    const char* const szPackageName =
        *static_cast<const char* const*>(pConstructorData);
    for (std::uint32_t nAlias = 0u;
         nAlias < m_nAliasCount; ++nAlias)
    {
        auto& alias = m_aliases[nAlias];
        if (!GameMemory::IsReadable(szPackageName, 1u) ||
            lstrcmpiA(
                szPackageName,
                alias.descriptor.szPackageName) != 0)
        {
            continue;
        }
        void* const pScreen = alias.pNativeFactory
            ? alias.pNativeFactory(pConstructorData)
            : nullptr;
        if (!alias.bConstructed)
        {
            alias.bConstructed = true;
            char szLine[224]{};
            wsprintfA(
                szLine,
                "custom FNG '%s' constructed by native controller '%s' (%s)",
                alias.descriptor.szPackageName,
                alias.descriptor.szNativeControllerPackage,
                pScreen ? "ok" : "failed");
            Log(szLine);
        }
        return pScreen;
    }
    return nullptr;
}

const char* CFEngScreenFactoryRegistry::ResourcePackageName(
    void* pResourceChunk) const
{
    const auto* const pChunk =
        static_cast<const std::uint8_t*>(pResourceChunk);
    if (!GameMemory::IsReadable(
            pChunk,
            kResourcePayloadOffset +
                kPackageNameOffset + 1u) ||
        *reinterpret_cast<const std::uint32_t*>(pChunk) !=
            kUncompressedResourceChunk)
    {
        return nullptr;
    }
    const auto* const pPayload =
        pChunk + kResourcePayloadOffset;
    if (*reinterpret_cast<const std::uint32_t*>(
            pPayload + kFEngSignatureOffset) !=
            kFEngChunkSignature ||
        *reinterpret_cast<const std::uint32_t*>(
            pPayload + kPackageSignatureOffset) !=
            kPackageHeaderSignature ||
        *reinterpret_cast<const std::uint32_t*>(
            pPayload + kPackageVersionOffset) <
            kMinimumPackageVersion)
    {
        return nullptr;
    }
    return reinterpret_cast<const char*>(
        pPayload + kPackageNameOffset);
}

void* CFEngScreenFactoryRegistry::OnAssociateFactory(
    void* pMetadata, void* pResourceChunk)
{
    void* const pResult = m_pAssociateFactory
        ? m_pAssociateFactory(pMetadata, pResourceChunk)
        : pMetadata;
    if (!pResult || !GameMemory::IsReadable(
            pMetadata,
            kMetadataFactoryRecordOffset + sizeof(void*)))
    {
        return pResult;
    }
    const char* const szPackageName =
        ResourcePackageName(pResourceChunk);
    if (!GameMemory::IsReadable(szPackageName, 1u))
    {
        return pResult;
    }

    for (std::uint32_t nAlias = 0u;
         nAlias < m_nAliasCount; ++nAlias)
    {
        auto& alias = m_aliases[nAlias];
        if (lstrcmpiA(
                szPackageName,
                alias.descriptor.szPackageName) != 0)
        {
            continue;
        }
        *reinterpret_cast<SFactoryRecord**>(
            static_cast<std::uint8_t*>(pMetadata) +
                kMetadataFactoryRecordOffset) =
            &alias.record;
        if (!alias.bBound)
        {
            alias.bBound = true;
            char szLine[224]{};
            wsprintfA(
                szLine,
                "custom FNG '%s' bound to native controller '%s'",
                alias.descriptor.szPackageName,
                alias.descriptor.szNativeControllerPackage);
            Log(szLine);
        }
        break;
    }
    return pResult;
}

void CFEngScreenFactoryRegistry::Log(
    const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

} // namespace cpa::nfs
