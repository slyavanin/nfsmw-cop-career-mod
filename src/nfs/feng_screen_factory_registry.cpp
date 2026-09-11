#include "nfs/feng_screen_factory_registry.hpp"
#include "core/x86.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{

constexpr std::size_t kNativeFactoryRecordSize = 8u;
constexpr std::size_t kNativeFactoryNameOffset = 0u;
constexpr std::size_t kNativeFactoryFunctionOffset = 4u;
constexpr std::size_t kMetadataFactoryRecordOffset = 0x28u;
constexpr std::size_t kMetadataScreenOffset = 0x1Cu;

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
            alias.record.pFactory = pFactory;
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
    auto* const pInstantiateTarget = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::function::InstantiateFEngScreen));
    constexpr std::size_t nInstantiateStolenSize =
        sizeof(profile::kExpectedInstantiateFEngScreenPrologue);
    if (!GameMemory::IsReadable(pTarget, nStolenSize) ||
        std::memcmp(
            pTarget,
            profile::kExpectedAssociateFEngScreenFactoryPrologue,
            nStolenSize) != 0 ||
        !GameMemory::IsReadable(
            pInstantiateTarget, nInstantiateStolenSize) ||
        std::memcmp(
            pInstantiateTarget,
            profile::kExpectedInstantiateFEngScreenPrologue,
            nInstantiateStolenSize) != 0)
    {
        Log("custom FNG registry signature mismatch");
        return false;
    }

    auto* const pTrampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, nStolenSize + cpa::x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!pTrampoline)
    {
        return false;
    }
    auto* const pInstantiateTrampoline =
        static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, nInstantiateStolenSize + cpa::x86::RelativeBranchSize,
            MEM_COMMIT | MEM_RESERVE,
            PAGE_EXECUTE_READWRITE));
    if (!pInstantiateTrampoline)
    {
        VirtualFree(pTrampoline, 0, MEM_RELEASE);
        return false;
    }
    std::memcpy(pTrampoline, pTarget, nStolenSize);
    CodePatcher::WriteRelativeJump(
        pTrampoline + nStolenSize,
        pTarget + nStolenSize);
    std::memcpy(
        pInstantiateTrampoline,
        pInstantiateTarget,
        nInstantiateStolenSize);
    CodePatcher::WriteRelativeJump(
        pInstantiateTrampoline + nInstantiateStolenSize,
        pInstantiateTarget + nInstantiateStolenSize);

    DWORD nOldProtection = 0u;
    if (!VirtualProtect(
            pTarget, nStolenSize,
            PAGE_EXECUTE_READWRITE,
            &nOldProtection))
    {
        VirtualFree(pTrampoline, 0, MEM_RELEASE);
        VirtualFree(pInstantiateTrampoline, 0, MEM_RELEASE);
        return false;
    }
    DWORD nInstantiateOldProtection = 0u;
    if (!VirtualProtect(
            pInstantiateTarget, nInstantiateStolenSize,
            PAGE_EXECUTE_READWRITE,
            &nInstantiateOldProtection))
    {
        DWORD nIgnored = 0u;
        VirtualProtect(
            pTarget, nStolenSize,
            nOldProtection, &nIgnored);
        VirtualFree(pTrampoline, 0, MEM_RELEASE);
        VirtualFree(pInstantiateTrampoline, 0, MEM_RELEASE);
        return false;
    }

    m_pAssociateTrampoline = pTrampoline;
    m_pInstantiateTrampoline = pInstantiateTrampoline;
    m_pAssociateFactory =
        reinterpret_cast<TAssociateFactory>(pTrampoline);
    m_pInstantiateScreen =
        reinterpret_cast<TInstantiateScreen>(
            pInstantiateTrampoline);
    s_pInstance = this;
    CodePatcher::WriteRelativeJump(
        pTarget,
        reinterpret_cast<const void*>(&AssociateFactory));
    for (std::size_t nByte = cpa::x86::RelativeBranchSize;
         nByte < nStolenSize; ++nByte)
    {
        pTarget[nByte] = cpa::x86::Nop;
    }
    CodePatcher::WriteRelativeJump(
        pInstantiateTarget,
        reinterpret_cast<const void*>(&InstantiateScreen));
    for (std::size_t nByte = cpa::x86::RelativeBranchSize;
         nByte < nInstantiateStolenSize; ++nByte)
    {
        pInstantiateTarget[nByte] = cpa::x86::Nop;
    }
    DWORD nIgnored = 0u;
    VirtualProtect(
        pTarget, nStolenSize,
        nOldProtection, &nIgnored);
    VirtualProtect(
        pInstantiateTarget, nInstantiateStolenSize,
        nInstantiateOldProtection, &nIgnored);
    FlushInstructionCache(
        GetCurrentProcess(), pTarget, nStolenSize);
    FlushInstructionCache(
        GetCurrentProcess(),
        pInstantiateTarget,
        nInstantiateStolenSize);

    m_bInstalled = true;
    Log("custom FNG controller registry installed at native parse and construct boundaries");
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

void CPA_FASTCALL CFEngScreenFactoryRegistry::InstantiateScreen(
    void* pMetadata, void*,
    void* pFrontendOwner, void* pContext)
{
    if (s_pInstance)
    {
        s_pInstance->OnInstantiateScreen(
            pMetadata, pFrontendOwner, pContext);
    }
}

void CFEngScreenFactoryRegistry::OnInstantiateScreen(
    void* pMetadata, void* pFrontendOwner, void* pContext)
{
    if (m_pInstantiateScreen)
    {
        m_pInstantiateScreen(
            pMetadata, pFrontendOwner, pContext);
    }
    if (!GameMemory::IsReadable(
            pMetadata,
            kMetadataFactoryRecordOffset + sizeof(void*)))
    {
        return;
    }
    auto*& pScreen = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(pMetadata) +
            kMetadataScreenOffset);
    if (pScreen)
    {
        return;
    }
    const auto* const pRecord =
        *reinterpret_cast<SFactoryRecord* const*>(
            static_cast<std::uint8_t*>(pMetadata) +
                kMetadataFactoryRecordOffset);
    for (std::uint32_t nAlias = 0u;
         nAlias < m_nAliasCount; ++nAlias)
    {
        auto& alias = m_aliases[nAlias];
        if (pRecord != &alias.record)
        {
            continue;
        }
        struct SConstructorData
        {
            const char* szPackageName;
            void* pFrontendOwner;
            void* pContext;
        } constructorData{
            alias.descriptor.szPackageName,
            pFrontendOwner,
            pContext};
        pScreen = alias.pNativeFactory
            ? alias.pNativeFactory(&constructorData)
            : nullptr;
        if (pScreen && alias.descriptor.pPostConstruct)
        {
            alias.descriptor.pPostConstruct(pScreen);
        }
        if (!alias.bConstructed)
        {
            alias.bConstructed = true;
            static constexpr std::size_t kLineCapacity = 224;
            char szLine[kLineCapacity]{};
            wsprintfA(
                szLine,
                "custom FNG '%s' constructed by native controller '%s' (%s)",
                alias.descriptor.szPackageName,
                alias.descriptor.szNativeControllerPackage,
                pScreen ? "ok" : "failed");
            Log(szLine);
        }
        return;
    }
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
            static constexpr std::size_t kLineCapacity = 224;
            char szLine[kLineCapacity]{};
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
