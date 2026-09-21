#include "frontend/feng_screen_factory_registry.hpp"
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
namespace
{
constexpr std::size_t kNativeFactoryRecordSize = 8u;
constexpr std::size_t kNativeFactoryNameOffset = 0u;
constexpr std::size_t kNativeFactoryFunctionOffset = 4u;
} // namespace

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
        Log("custom FNG registry could not resolve a native controller");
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
        Log("custom FNG registry signature mismatch");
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
    Log("custom FNG controller registry installed at native parse and construct boundaries");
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
    if (!pResult || !FEngScreenMetadataView(pMetadata).IsValid())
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
        FEngScreenMetadataView(pMetadata).SetFactory(&alias.record);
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
            Log(szLine);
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
    if (!FEngScreenMetadataView(pMetadata).IsValid())
    {
        return;
    }
    auto* pScreen = FEngScreenMetadataView(pMetadata).GetScreen();
    if (pScreen)
    {
        return;
    }
    const auto* const pRecord = FEngScreenMetadataView(pMetadata).GetFactory();
    for (std::uint32_t nAlias = 0u; nAlias < m_nAliasCount; ++nAlias)
    {
        auto& alias = m_aliases[nAlias];
        if (pRecord != &alias.record)
        {
            continue;
        }
        FEngScreenConstructorData constructorData{alias.descriptor.szPackageName, pFrontendOwner, pContext};
        pScreen = alias.pNativeFactory ? alias.pNativeFactory(&constructorData) : nullptr;
        FEngScreenMetadataView(pMetadata).SetScreen(pScreen);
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
            Log(szLine);
        }
        return;
    }
}

bool CFEngScreenFactoryRegistry::ResolveNativeFactories()
{
    auto* const pBegin = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::global::FEngScreenFactoryTableBegin
    ));
    auto* const pEnd = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::global::FEngScreenFactoryTableEnd
    ));
    if (!GameMemory::IsReadable(pBegin, static_cast<std::size_t>(pEnd - pBegin)))
    {
        return false;
    }

    for (std::uint32_t nAlias = 0u; nAlias < m_nAliasCount; ++nAlias)
    {
        auto& alias = m_aliases[nAlias];
        for (auto* pRecord = pBegin; pRecord < pEnd; pRecord += kNativeFactoryRecordSize)
        {
            const auto* const szName = *reinterpret_cast<const char* const*>(pRecord + kNativeFactoryNameOffset);
            if (!GameMemory::IsReadable(szName, 1u) || lstrcmpiA(
                    szName,
                    alias.descriptor.szNativeControllerPackage
                ) != 0)
            {
                continue;
            }
            const auto pFactory = *reinterpret_cast<const TScreenFactory*>(pRecord + kNativeFactoryFunctionOffset);
            if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(pFactory)))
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


void CFEngScreenFactoryRegistry::Log(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

CFEngScreenFactoryRegistry* CFEngScreenFactoryRegistry::s_pInstance = nullptr;
} // namespace cpa::nfs
