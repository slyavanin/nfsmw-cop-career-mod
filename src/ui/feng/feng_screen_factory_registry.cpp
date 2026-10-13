#include "ui/feng/feng_screen_factory_registry.hpp"
#include "platform/logger.hpp"
#include "ui/feng/feng_screen_factory_table.hpp"
#include "platform/x86.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
bool CFEngScreenFactoryRegistry::RegisterAlias(const SControllerAlias& descriptor)
{
    if (m_bInstalled || m_nAliasCount >= MaximumAliases || !descriptor.szPackageName || descriptor.szPackageName[0] ==
        '\0' || !descriptor.szNativeControllerPackage || descriptor.szNativeControllerPackage[0] == '\0')
    {
        return false;
    }
    for (std::uint32_t nAlias = 0u; nAlias < m_nAliasCount; ++nAlias)
    {
        if (lstrcmpiA(m_aliases[nAlias].descriptor.szPackageName, descriptor.szPackageName) == 0)
        {
            return false;
        }
    }
    auto& alias = m_aliases[m_nAliasCount++];
    alias.descriptor = descriptor;
    alias.record.szPackageName = descriptor.szPackageName;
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
        NFSLogError("custom FNG registry could not resolve a native controller");
        return false;
    }

    auto* const pTarget = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::function::AssociateFEngScreenFactory
    ));
    constexpr std::size_t nStolenSize = sizeof(profile::kExpectedAssociateFEngScreenFactoryPrologue);
    auto* const pInstantiateTarget = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::function::InstantiateFEngScreen
    ));
    constexpr std::size_t nInstantiateStolenSize = sizeof(profile::kExpectedInstantiateFEngScreenPrologue);
    if (!GameMemory::IsReadable(pTarget, nStolenSize) || std::memcmp(
            pTarget,
            profile::kExpectedAssociateFEngScreenFactoryPrologue,
            nStolenSize
        ) != 0 || !GameMemory::IsReadable(pInstantiateTarget, nInstantiateStolenSize) || std::memcmp(
            pInstantiateTarget,
            profile::kExpectedInstantiateFEngScreenPrologue,
            nInstantiateStolenSize
        ) != 0)
    {
        NFSLogWarning("custom FNG registry signature mismatch");
        return false;
    }

    auto* const pTrampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr,
        nStolenSize + x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE
    ));
    if (!pTrampoline)
    {
        return false;
    }
    auto* const pInstantiateTrampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr,
        nInstantiateStolenSize + x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE
    ));
    if (!pInstantiateTrampoline)
    {
        VirtualFree(pTrampoline, 0, MEM_RELEASE);
        return false;
    }
    std::memcpy(pTrampoline, pTarget, nStolenSize);
    CodePatcher::WriteRelativeJump(pTrampoline + nStolenSize, pTarget + nStolenSize);
    std::memcpy(pInstantiateTrampoline, pInstantiateTarget, nInstantiateStolenSize);
    CodePatcher::WriteRelativeJump(
        pInstantiateTrampoline + nInstantiateStolenSize,
        pInstantiateTarget + nInstantiateStolenSize
    );

    DWORD nOldProtection = 0u;
    if (!VirtualProtect(pTarget, nStolenSize, PAGE_EXECUTE_READWRITE, &nOldProtection))
    {
        VirtualFree(pTrampoline, 0, MEM_RELEASE);
        VirtualFree(pInstantiateTrampoline, 0, MEM_RELEASE);
        return false;
    }
    DWORD nInstantiateOldProtection = 0u;
    if (!VirtualProtect(pInstantiateTarget, nInstantiateStolenSize, PAGE_EXECUTE_READWRITE, &nInstantiateOldProtection))
    {
        DWORD nIgnored = 0u;
        VirtualProtect(pTarget, nStolenSize, nOldProtection, &nIgnored);
        VirtualFree(pTrampoline, 0, MEM_RELEASE);
        VirtualFree(pInstantiateTrampoline, 0, MEM_RELEASE);
        return false;
    }

    m_pAssociateTrampoline = pTrampoline;
    m_pInstantiateTrampoline = pInstantiateTrampoline;
    m_pAssociateFactory = reinterpret_cast<TAssociateFactory>(pTrampoline);
    m_pInstantiateScreen = reinterpret_cast<TInstantiateScreen>(pInstantiateTrampoline);
    s_pInstance = this;
    CodePatcher::WriteRelativeJump(pTarget, reinterpret_cast<const void*>(&AssociateFactory));
    for (std::size_t nByte = x86::RelativeBranchSize; nByte < nStolenSize; ++nByte)
    {
        pTarget[nByte] = x86::Nop;
    }
    CodePatcher::WriteRelativeJump(pInstantiateTarget, reinterpret_cast<const void*>(&InstantiateScreen));
    for (std::size_t nByte = x86::RelativeBranchSize; nByte < nInstantiateStolenSize; ++nByte)
    {
        pInstantiateTarget[nByte] = x86::Nop;
    }
    DWORD nIgnored = 0u;
    VirtualProtect(pTarget, nStolenSize, nOldProtection, &nIgnored);
    VirtualProtect(pInstantiateTarget, nInstantiateStolenSize, nInstantiateOldProtection, &nIgnored);
    FlushInstructionCache(GetCurrentProcess(), pTarget, nStolenSize);
    FlushInstructionCache(GetCurrentProcess(), pInstantiateTarget, nInstantiateStolenSize);

    m_bInstalled = true;
    NFSLog("custom FNG controller registry installed at native parse and construct boundaries");
    return true;
}

native::FEngScreenMetadata* CPA_FASTCALL CFEngScreenFactoryRegistry::AssociateFactory(
    native::FEngScreenMetadata* pMetadata,
    void*,
    native::FEngResourceChunk* pResourceChunk
)
{
    return s_pInstance ? s_pInstance->OnAssociateFactory(pMetadata, pResourceChunk) : pMetadata;
}

void CPA_FASTCALL CFEngScreenFactoryRegistry::InstantiateScreen(
    native::FEngScreenMetadata* pMetadata,
    void*,
    native::FrontendOwner* pFrontendOwner,
    native::FrontendScreenContext* pContext
)
{
    if (s_pInstance)
    {
        s_pInstance->OnInstantiateScreen(pMetadata, pFrontendOwner, pContext);
    }
}

native::FEngScreenMetadata* CFEngScreenFactoryRegistry::OnAssociateFactory(
    native::FEngScreenMetadata* pMetadata,
    native::FEngResourceChunk* pResourceChunk
)
{
    native::FEngScreenMetadata* const pResult = m_pAssociateFactory
                                                    ? m_pAssociateFactory(pMetadata, pResourceChunk)
                                                    : pMetadata;
    const auto metadata = FEngScreenMetadataView(pMetadata);
    if (!pResult || !metadata.IsValid())
    {
        return pResult;
    }
    const char* const szPackageName = FEngResourceChunkView(pResourceChunk).GetPackageName();
    if (!GameMemory::IsReadable(szPackageName, 1u))
    {
        return pResult;
    }

    for (std::uint32_t nAlias = 0u; nAlias < m_nAliasCount; ++nAlias)
    {
        auto& alias = m_aliases[nAlias];
        if (lstrcmpiA(szPackageName, alias.descriptor.szPackageName) != 0)
        {
            continue;
        }
        metadata.SetFactory(&alias.record);
        if (!alias.bBound)
        {
            alias.bBound = true;
            static constexpr std::size_t kLineCapacity = 224;
            char szLine[kLineCapacity]{};
            wsprintfA(
                szLine,
                "custom FNG '%s' bound to native controller '%s'",
                alias.descriptor.szPackageName,
                alias.descriptor.szNativeControllerPackage
            );
            NFSLog(szLine);
        }
        break;
    }
    return pResult;
}

void CFEngScreenFactoryRegistry::OnInstantiateScreen(
    native::FEngScreenMetadata* pMetadata,
    native::FrontendOwner* pFrontendOwner,
    native::FrontendScreenContext* pContext
)
{
    if (m_pInstantiateScreen)
    {
        m_pInstantiateScreen(pMetadata, pFrontendOwner, pContext);
    }
    const auto metadata = FEngScreenMetadataView(pMetadata);
    if (!metadata.IsValid())
    {
        return;
    }
    auto* pScreen = metadata.GetScreen();
    if (pScreen)
    {
        return;
    }
    const auto* const pRecord = metadata.GetFactory();
    for (std::uint32_t nAlias = 0u; nAlias < m_nAliasCount; ++nAlias)
    {
        auto& alias = m_aliases[nAlias];
        if (pRecord != &alias.record)
        {
            continue;
        }
        FEngScreenConstructorData constructorData{alias.descriptor.szPackageName, pFrontendOwner, pContext};
        pScreen = alias.pNativeFactory ? alias.pNativeFactory(&constructorData) : nullptr;
        metadata.SetScreen(pScreen);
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
                pScreen ? "ok" : "failed"
            );
            NFSLog(szLine);
        }
        return;
    }
}

bool CFEngScreenFactoryRegistry::ResolveNativeFactories()
{
    const FEngScreenFactoryTableView table;
    if (!table.IsValid())
    {
        return false;
    }

    for (std::uint32_t nAlias = 0u; nAlias < m_nAliasCount; ++nAlias)
    {
        auto& alias = m_aliases[nAlias];
        if (const auto* record = table.FindRecord(alias.descriptor.szNativeControllerPackage))
        {
            const auto factory = record->pFactory;
            if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(factory)))
            {
                return false;
            }
            alias.pNativeFactory = factory;
            alias.record.pFactory = factory;
        }
        if (!alias.pNativeFactory)
        {
            return false;
        }
    }
    return true;
}


void CFEngScreenFactoryRegistry::NFSLog(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

CFEngScreenFactoryRegistry* CFEngScreenFactoryRegistry::s_pInstance = nullptr;
} // namespace cpa::nfs
