#include "nfs/main_menu_framework.hpp"
#include "core/x86.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs
{

namespace {
constexpr unsigned kTextureResolvePollLimit = 600u;

constexpr char kMainMenuPackage[] = "MainMenu.fng";
constexpr char kMainMenuObjectFormat[] = "option_%u";
constexpr std::uint32_t kMaximumMainMenuOptionIndex = 64u;
constexpr std::size_t kFactoryRecordSize = 8u;
constexpr std::size_t kFactoryNameOffset = 0u;
constexpr std::size_t kFactoryFunctionOffset = 4u;
constexpr std::size_t kScreenVirtualCount = game::slot::FrontendScreenVirtualCount;
constexpr std::size_t kControllerVirtualCount = game::slot::FrontendControllerVirtualCount;
constexpr std::size_t kNotifySlot = 1u;
constexpr std::size_t kRefreshSlot = 3u;
constexpr std::size_t kControllerTickSlot = 1u;

template <typename TFunction>
TFunction RebasedFunction(std::uintptr_t nPreferredAddress)
{
    return reinterpret_cast<TFunction>(
        GameMemory::Rebase(nPreferredAddress));
}

bool IsExecutableFunction(const void* pFunction)
{
    return GameMemory::IsExecutableAddress(pFunction);
}

bool PatchRelativeCall(
    std::uintptr_t nPreferredAddress,
    const void* pReplacement,
    void** ppPreviousTarget)
{
    auto* const pCall = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(nPreferredAddress));
    if (!GameMemory::IsReadable(pCall, cpa::x86::RelativeBranchSize) ||
        pCall[0] != cpa::x86::CallRelative || !pReplacement || !ppPreviousTarget)
    {
        return false;
    }
    std::int32_t nCurrentDisplacement = 0;
    std::memcpy(
        &nCurrentDisplacement, pCall + 1u,
        sizeof(nCurrentDisplacement));
    void* const pPreviousTarget =
        pCall + cpa::x86::RelativeBranchSize + nCurrentDisplacement;
    if (!IsExecutableFunction(pPreviousTarget))
    {
        return false;
    }
    const std::intptr_t nReplacementDisplacement =
        reinterpret_cast<std::intptr_t>(pReplacement) -
        reinterpret_cast<std::intptr_t>(pCall + cpa::x86::RelativeBranchSize);
    if (nReplacementDisplacement < INT32_MIN ||
        nReplacementDisplacement > INT32_MAX)
    {
        return false;
    }
    const auto nNewDisplacement =
        static_cast<std::int32_t>(nReplacementDisplacement);
    DWORD nOldProtection = 0;
    if (!VirtualProtect(
            pCall, cpa::x86::RelativeBranchSize, PAGE_EXECUTE_READWRITE,
            &nOldProtection))
    {
        return false;
    }
    std::memcpy(
        pCall + 1u, &nNewDisplacement,
        sizeof(nNewDisplacement));
    DWORD nIgnoredProtection = 0;
    VirtualProtect(
        pCall, cpa::x86::RelativeBranchSize, nOldProtection,
        &nIgnoredProtection);
    FlushInstructionCache(GetCurrentProcess(), pCall, cpa::x86::RelativeBranchSize);
    *ppPreviousTarget = pPreviousTarget;
    return true;
}

} // namespace

CMainMenuFramework* CMainMenuFramework::s_pInstance = nullptr;

bool CMainMenuFramework::RegisterItem(
    const SItemDescriptor& descriptor,
    TItemHandle* pHandle)
{
    if (m_bInstalled || m_nItemCount >= MaximumItems ||
        !descriptor.szId || descriptor.szId[0] == '\0' ||
        descriptor.nIconHash == 0u || !descriptor.pActivate)
    {
        return false;
    }
    for (std::uint32_t nItem = 0u;
         nItem < m_nItemCount; ++nItem)
    {
        if (lstrcmpiA(
                m_items[nItem].descriptor.szId,
                descriptor.szId) == 0)
        {
            return false;
        }
    }
    const TItemHandle nHandle = m_nItemCount++;
    m_items[nHandle].descriptor = descriptor;
    if (pHandle)
    {
        *pHandle = nHandle;
    }
    return true;
}

bool CMainMenuFramework::Install(
    TLog pLog,
    TEnsureResources pEnsureResources)
{
    if (m_bInstalled)
    {
        return s_pInstance == this;
    }
    if (m_nItemCount == 0u)
    {
        return false;
    }
    m_pLog = pLog;
    m_pEnsureResources = pEnsureResources;

    auto* const pRecord = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::global::FEngScreenFactoryTableBegin));
    if (!GameMemory::IsReadable(pRecord, kFactoryRecordSize))
    {
        Log("MainMenu framework unavailable: factory record unreadable");
        return false;
    }
    const auto* const szPackageName =
        *reinterpret_cast<const char* const*>(
            pRecord + kFactoryNameOffset);
    if (!GameMemory::IsReadable(
            szPackageName, sizeof(kMainMenuPackage)) ||
        std::memcmp(
            szPackageName, kMainMenuPackage,
            sizeof(kMainMenuPackage)) != 0)
    {
        Log("MainMenu framework unavailable: registry signature mismatch");
        return false;
    }

    auto* const pFactoryField =
        reinterpret_cast<TScreenFactory*>(
            pRecord + kFactoryFunctionOffset);
    const TScreenFactory pCurrentFactory = *pFactoryField;
    if (pCurrentFactory == &CreateMainMenu)
    {
        return s_pInstance == this;
    }
    if (!IsExecutableFunction(
            reinterpret_cast<const void*>(pCurrentFactory)))
    {
        Log("MainMenu framework unavailable: active factory is invalid");
        return false;
    }
    const auto pDestructor = reinterpret_cast<void*>(
        GameMemory::Rebase(
            game::address::function::DestroyMainMenuIconOption));
    if (!IsExecutableFunction(pDestructor))
    {
        Log("MainMenu framework unavailable: IconOption destructor invalid");
        return false;
    }
    m_optionVTable[0] = pDestructor;
    m_optionVTable[1] =
        reinterpret_cast<void*>(&ReactCustomItem);
    m_pPreviousFactory = pCurrentFactory;
    s_pInstance = this;

    DWORD nOldProtection = 0;
    if (!VirtualProtect(
            pFactoryField, sizeof(*pFactoryField),
            PAGE_READWRITE, &nOldProtection))
    {
        s_pInstance = nullptr;
        m_pPreviousFactory = nullptr;
        Log("MainMenu framework unavailable: factory record protected");
        return false;
    }
    *pFactoryField = &CreateMainMenu;
    DWORD nIgnoredProtection = 0;
    VirtualProtect(
        pFactoryField, sizeof(*pFactoryField),
        nOldProtection, &nIgnoredProtection);
    FlushInstructionCache(
        GetCurrentProcess(), pFactoryField,
        sizeof(*pFactoryField));

    if (!InstallNativeBuildHooks())
    {
        DWORD nRollbackProtection = 0;
        if (VirtualProtect(
                pFactoryField, sizeof(*pFactoryField),
                PAGE_READWRITE, &nRollbackProtection))
        {
            *pFactoryField = pCurrentFactory;
            DWORD nIgnored = 0;
            VirtualProtect(
                pFactoryField, sizeof(*pFactoryField),
                nRollbackProtection, &nIgnored);
        }
        s_pInstance = nullptr;
        m_pPreviousFactory = nullptr;
        Log("MainMenu framework unavailable: native build hooks failed");
        return false;
    }
    m_bInstalled = true;
    static constexpr std::size_t kLineCapacity = 128;
    char szLine[kLineCapacity]{};
    wsprintfA(
        szLine,
        "MainMenu framework installed with %u registered item(s)",
        static_cast<unsigned>(m_nItemCount));
    Log(szLine);
    return true;
}

bool CMainMenuFramework::InstallNativeBuildHooks()
{
    auto* const pBuildCall = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::callsite::UIMainBuildOptions));
    auto* const pFinalizeCall = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::callsite::UIMainFinalizeOptions));
    if (!GameMemory::IsReadable(pBuildCall, cpa::x86::RelativeBranchSize) ||
        !GameMemory::IsReadable(pFinalizeCall, cpa::x86::RelativeBranchSize) ||
        pBuildCall[0] != profile::kExpectedUIMainBuildOptionsCall[0] ||
        pFinalizeCall[0] !=
            profile::kExpectedUIMainFinalizeOptionsCall[0])
    {
        return false;
    }
    const bool bStockBuildCall =
        std::memcmp(
            pBuildCall,
            profile::kExpectedUIMainBuildOptionsCall,
            sizeof(profile::kExpectedUIMainBuildOptionsCall)) == 0;
    const bool bStockFinalizeCall =
        std::memcmp(
            pFinalizeCall,
            profile::kExpectedUIMainFinalizeOptionsCall,
            sizeof(profile::kExpectedUIMainFinalizeOptionsCall)) == 0;

    void* pPreviousBuild = nullptr;
    if (!PatchRelativeCall(
            game::address::callsite::UIMainBuildOptions,
            reinterpret_cast<const void*>(&BuildMainMenuOptions),
            &pPreviousBuild))
    {
        return false;
    }
    m_pPreviousBuildOptions =
        reinterpret_cast<TBuildOptions>(pPreviousBuild);

    void* pPreviousFinalize = nullptr;
    if (!PatchRelativeCall(
            game::address::callsite::UIMainFinalizeOptions,
            reinterpret_cast<const void*>(&FinalizeMainMenuOptions),
            &pPreviousFinalize))
    {
        void* pIgnored = nullptr;
        PatchRelativeCall(
            game::address::callsite::UIMainBuildOptions,
            pPreviousBuild, &pIgnored);
        m_pPreviousBuildOptions = nullptr;
        return false;
    }
    m_pPreviousGetLastButton =
        reinterpret_cast<TGetLastButton>(pPreviousFinalize);
    if (!bStockBuildCall || !bStockFinalizeCall)
    {
        Log("MainMenu framework chained an existing build hook");
    }
    return true;
}

bool CMainMenuFramework::PreparePackageSlots(void* pPackage)
{
    if (!m_bInstalled)
    {
        return false;
    }
    if (m_nPendingInitialButton != 0u)
    {
        using TSetLastButton = void(CPA_CDECL*)(
            const char* szPackageName,
            std::uint32_t nButton);
        const auto pSetLastButton =
            RebasedFunction<TSetLastButton>(
                game::address::function::
                    SetFEngPackageLastButton);
        const auto* const szPackageName =
            GameMemory::IsReadable(
                pPackage,
                game::layout::FEPackageName +
                    sizeof(const char*))
                ? game::Field<const char*>(
                      pPackage,
                      game::layout::FEPackageName)
                : nullptr;
        if (GameMemory::IsReadable(
                szPackageName,
                sizeof(kMainMenuPackage)) &&
            IsExecutableFunction(
                reinterpret_cast<const void*>(
                    pSetLastButton)))
        {
            pSetLastButton(
                szPackageName,
                m_nPendingInitialButton);
            m_nPendingInitialButton = 0u;
            Log("MainMenu framework restored custom-item focus through native last-button state");
        }
    }
    for (std::uint32_t nItem = 0u;
         nItem < m_nItemCount; ++nItem)
    {
        if (!PrepareNextPackageSlot(pPackage))
        {
            static constexpr std::size_t kLineCapacity = 128;
            char szLine[kLineCapacity]{};
            wsprintfA(
                szLine,
                "MainMenu framework failed to reserve slot for item %u",
                static_cast<unsigned>(nItem));
            Log(szLine);
            return false;
        }
    }
    return true;
}

bool CMainMenuFramework::RememberItemFocusForNextStartup(
    TItemHandle nItem)
{
    if (nItem >= m_nItemCount ||
        !GameMemory::IsReadable(
            m_pActiveMainMenuScreen,
            game::layout::UIMainSize) ||
        game::Field<void*>(
            m_pActiveMainMenuScreen,
            game::layout::IconScrollerCurrentOption) !=
            m_items[nItem].pOption)
    {
        return false;
    }
    using TGetCurrentOptionIndex =
        std::uint32_t(CPA_THISCALL*)(void* pController);
    const auto pGetCurrentOptionIndex =
        RebasedFunction<TGetCurrentOptionIndex>(
            game::address::function::
                IconScrollerGetCurrentOptionIndex);
    if (!IsExecutableFunction(
            reinterpret_cast<const void*>(
                pGetCurrentOptionIndex)))
    {
        return false;
    }
    auto* const pController =
        static_cast<std::uint8_t*>(
            m_pActiveMainMenuScreen) +
        game::layout::IconScrollerController;
    const std::uint32_t nButton =
        pGetCurrentOptionIndex(pController);
    if (nButton == 0u || nButton > UINT8_MAX)
    {
        return false;
    }
    m_nPendingInitialButton = nButton;
    return true;
}

bool CMainMenuFramework::PrepareNextPackageSlot(void* pPackage)
{
    using THash = std::uint32_t(CPA_CDECL*)(const char* szText);
    using TFindObject = void*(CPA_THISCALL*)(
        void* pPackage, std::uint32_t nHash);
    const auto pHash = RebasedFunction<THash>(
        game::address::function::FEHashUpper);
    const auto pFindObject = RebasedFunction<TFindObject>(
        game::address::function::FEPackageFindObjectByHash);
    if (!GameMemory::IsReadable(
            pPackage,
            game::layout::FEPackageObjectTail + sizeof(void*)) ||
        !IsExecutableFunction(
            reinterpret_cast<const void*>(pHash)) ||
        !IsExecutableFunction(
            reinterpret_cast<const void*>(pFindObject)))
    {
        return false;
    }
    for (std::uint32_t nOptionIndex = 1u;
         nOptionIndex <= kMaximumMainMenuOptionIndex;
         ++nOptionIndex)
    {
        static constexpr std::size_t kObjectNameCapacity = 32;
        char szObjectName[kObjectNameCapacity]{};
        wsprintfA(
            szObjectName, kMainMenuObjectFormat,
            static_cast<unsigned>(nOptionIndex));
        if (!pFindObject(pPackage, pHash(szObjectName)))
        {
            return PreparePackageSlot(pPackage, nOptionIndex);
        }
    }
    return false;
}

bool CMainMenuFramework::PreparePackageSlot(
    void* pPackage, std::uint32_t nOptionIndex)
{
    if (!GameMemory::IsReadable(
            pPackage,
            game::layout::FEPackageObjectTail + sizeof(void*)))
    {
        return false;
    }
    const auto* const szPackageName = game::Field<const char*>(
        pPackage, game::layout::FEPackageName);
    if (!GameMemory::IsReadable(
            szPackageName, sizeof(kMainMenuPackage)) ||
        lstrcmpiA(szPackageName, kMainMenuPackage) != 0 ||
        nOptionIndex < 1u ||
        nOptionIndex > kMaximumMainMenuOptionIndex)
    {
        return false;
    }

    using THash = std::uint32_t(CPA_CDECL*)(const char* szText);
    using TFindObject = void*(CPA_THISCALL*)(
        void* pPackage, std::uint32_t nHash);
    using TClone = void*(CPA_THISCALL*)(
        void* pObject, bool bCopyChildren);
    const auto pHash = RebasedFunction<THash>(
        game::address::function::FEHashUpper);
    const auto pFindObject = RebasedFunction<TFindObject>(
        game::address::function::FEPackageFindObjectByHash);
    if (!IsExecutableFunction(
            reinterpret_cast<const void*>(pHash)) ||
        !IsExecutableFunction(
            reinterpret_cast<const void*>(pFindObject)))
    {
        return false;
    }

    static constexpr std::size_t kTargetNameCapacity = 32;
    char szTargetName[kTargetNameCapacity]{};
    wsprintfA(
        szTargetName, kMainMenuObjectFormat,
        static_cast<unsigned>(nOptionIndex));
    const std::uint32_t nTargetHash = pHash(szTargetName);
    if (pFindObject(pPackage, nTargetHash))
    {
        return true;
    }

    void* pCloneTarget = nullptr;
    std::uint32_t nSourceIndex = nOptionIndex;
    static constexpr std::size_t kSourceNameCapacity = 32;
    char szSourceName[kSourceNameCapacity]{};
    while (!pCloneTarget && nSourceIndex > 1u)
    {
        --nSourceIndex;
        wsprintfA(
            szSourceName, kMainMenuObjectFormat,
            static_cast<unsigned>(nSourceIndex));
        pCloneTarget = pFindObject(
            pPackage, pHash(szSourceName));
    }
    if (!GameMemory::IsReadable(
            pCloneTarget, game::layout::FEObjectSize))
    {
        return false;
    }
    const auto pClone = GameMemory::VirtualFunction<TClone>(
        pCloneTarget, 1u);
    if (!pClone || !IsExecutableFunction(
            reinterpret_cast<const void*>(pClone)))
    {
        return false;
    }
    void* const pCloneObject = pClone(pCloneTarget, false);
    if (!GameMemory::IsReadable(
            pCloneObject, game::layout::FEObjectSize))
    {
        return false;
    }
    game::Field<std::uint32_t>(
        pCloneObject, game::layout::FEObjectNameHash) =
        nTargetHash;
    game::Field<void*>(
        pCloneObject, game::layout::FEObjectCached) = nullptr;

    void* const pNext = game::Field<void*>(
        pCloneTarget, game::layout::FEObjectNext);
    game::Field<void*>(
        pCloneObject, game::layout::FEObjectPrevious) =
        pCloneTarget;
    game::Field<void*>(
        pCloneObject, game::layout::FEObjectNext) = pNext;
    game::Field<void*>(
        pCloneTarget, game::layout::FEObjectNext) = pCloneObject;
    if (GameMemory::IsReadable(
            pNext,
            game::layout::FEObjectPrevious + sizeof(void*)))
    {
        game::Field<void*>(
            pNext, game::layout::FEObjectPrevious) =
            pCloneObject;
    }
    if (game::Field<void*>(
            pPackage, game::layout::FEPackageObjectTail) ==
        pCloneTarget)
    {
        game::Field<void*>(
            pPackage, game::layout::FEPackageObjectTail) =
            pCloneObject;
    }
    ++game::Field<std::uint32_t>(
        pPackage, game::layout::FEPackageObjectCount);
    if (!pFindObject(pPackage, nTargetHash))
    {
        return false;
    }
    static constexpr std::size_t kLineCapacity = 160;
    char szLine[kLineCapacity]{};
    wsprintfA(
        szLine,
        "MainMenu framework linked option_%u from option_%u before Startup",
        static_cast<unsigned>(nOptionIndex),
        static_cast<unsigned>(nSourceIndex));
    Log(szLine);
    return true;
}

bool CMainMenuFramework::PrepareActivePackageSlot(
    std::uint32_t nOptionIndex)
{
    auto** const pManager = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::FEngManager));
    if (!GameMemory::IsReadable(pManager) || !*pManager)
    {
        return false;
    }
    using TFindPackage = void*(CPA_THISCALL*)(
        void* pManager, const char* szPackageName);
    const auto pFindPackage = RebasedFunction<TFindPackage>(
        game::address::function::FEngFindPackage);
    if (!IsExecutableFunction(
            reinterpret_cast<const void*>(pFindPackage)))
    {
        return false;
    }
    return PreparePackageSlot(
        pFindPackage(*pManager, kMainMenuPackage),
        nOptionIndex);
}

void* CPA_CDECL CMainMenuFramework::CreateMainMenu(
    void* pConstructorData)
{
    return s_pInstance
        ? s_pInstance->OnCreateMainMenu(pConstructorData)
        : nullptr;
}

std::uint32_t CPA_FASTCALL CMainMenuFramework::ReactCustomItem(
    void* pOption, void*, const char* szPackageName,
    std::uint32_t nMessage, void* pObject,
    std::uint32_t nParam1, std::uint32_t nParam2)
{
    return s_pInstance
        ? s_pInstance->OnReactCustomItem(
              pOption, szPackageName, nMessage,
              pObject, nParam1, nParam2)
        : 0u;
}

void CPA_FASTCALL CMainMenuFramework::NotifyMainMenu(
    void* pScreen, void*, std::uint32_t nMessage,
    void* pObject, std::uint32_t nParam1,
    std::uint32_t nParam2)
{
    if (s_pInstance)
    {
        s_pInstance->OnMainMenuNotify(
            pScreen, nMessage, pObject,
            nParam1, nParam2);
    }
}

void CPA_FASTCALL CMainMenuFramework::RefreshMainMenu(
    void* pScreen, void*)
{
    if (s_pInstance)
    {
        s_pInstance->OnMainMenuRefresh(pScreen);
    }
}

void CPA_FASTCALL CMainMenuFramework::TickMainMenuController(
    void* pController, void*)
{
    if (s_pInstance)
    {
        s_pInstance->OnMainMenuControllerTick(pController);
    }
}

void CPA_FASTCALL CMainMenuFramework::BuildMainMenuOptions(
    void* pScreen, void*)
{
    if (s_pInstance)
    {
        s_pInstance->OnBuildMainMenuOptions(pScreen);
    }
}

bool CPA_CDECL CMainMenuFramework::FinalizeMainMenuOptions(
    void* pPackageName)
{
    if (!s_pInstance || !s_pInstance->m_pPreviousGetLastButton)
    {
        return false;
    }
    s_pInstance->OnBeforeMainMenuFinalize(
        s_pInstance->m_pBuildingMainMenuScreen,
        static_cast<const char*>(pPackageName));
    return s_pInstance->m_pPreviousGetLastButton(pPackageName);
}

void* CMainMenuFramework::OnCreateMainMenu(
    void* pConstructorData)
{
    if (!m_pPreviousFactory)
    {
        return nullptr;
    }
    if (m_pEnsureResources)
    {
        m_pEnsureResources();
    }
    m_pActiveMainMenuScreen = nullptr;
    m_pBuildingMainMenuScreen = nullptr;
    for (std::uint32_t nItem = 0u;
         nItem < m_nItemCount; ++nItem)
    {
        m_items[nItem].pOption = nullptr;
        m_items[nItem].bPresentationLogged = false;
    }
    void* const pScreen = m_pPreviousFactory(pConstructorData);
    if (!GameMemory::IsReadable(
            pScreen, game::layout::UIMainSize))
    {
        Log("MainMenu framework: factory returned invalid screen");
        return pScreen;
    }
    m_pActiveMainMenuScreen = pScreen;
    bool bAnyItem = false;
    for (std::uint32_t nItem = 0u;
         nItem < m_nItemCount; ++nItem)
    {
        bAnyItem = bAnyItem || GameMemory::IsReadable(
            m_items[nItem].pOption,
            game::layout::IconOptionSize);
    }
    if (!bAnyItem)
    {
        Log("MainMenu framework: no registered item reached native finalization");
        return pScreen;
    }
    if (!ReplaceMainMenuVTable(pScreen))
    {
        Log("MainMenu framework: callback vtables could not be wrapped");
        return pScreen;
    }
    RefreshPresentations(pScreen);
    return pScreen;
}

void CMainMenuFramework::OnBuildMainMenuOptions(void* pScreen)
{
    if (!m_pPreviousBuildOptions)
    {
        return;
    }
    void* const pPreviousBuildingScreen =
        m_pBuildingMainMenuScreen;
    m_pBuildingMainMenuScreen = pScreen;
    m_pPreviousBuildOptions(pScreen);
    m_pBuildingMainMenuScreen = pPreviousBuildingScreen;
}

void CMainMenuFramework::OnBeforeMainMenuFinalize(
    void* pScreen, const char* szPackageName)
{
    if (!GameMemory::IsReadable(
            pScreen, game::layout::UIMainSize) ||
        !GameMemory::IsReadable(
            szPackageName, sizeof(kMainMenuPackage)) ||
        lstrcmpiA(szPackageName, kMainMenuPackage) != 0)
    {
        return;
    }
    for (std::uint32_t nItem = 0u;
         nItem < m_nItemCount; ++nItem)
    {
        const std::uint32_t nOptionIndex =
            game::Field<std::uint32_t>(
                pScreen,
                game::layout::IconScrollerNextOptionIndex);
        if (!PrepareActivePackageSlot(nOptionIndex) ||
            !AddItem(pScreen, nItem, nOptionIndex))
        {
            static constexpr std::size_t kLineCapacity = 160;
            char szLine[kLineCapacity]{};
            wsprintfA(
                szLine,
                "MainMenu framework skipped item '%s' at option_%u",
                m_items[nItem].descriptor.szId,
                static_cast<unsigned>(nOptionIndex));
            Log(szLine);
            continue;
        }
        static constexpr std::size_t kLineCapacity = 160;
        char szLine[kLineCapacity]{};
        wsprintfA(
            szLine,
            "MainMenu framework inserted '%s' as option_%u before finalization",
            m_items[nItem].descriptor.szId,
            static_cast<unsigned>(nOptionIndex));
        Log(szLine);
    }
    m_pActiveMainMenuScreen = pScreen;
}

bool CMainMenuFramework::AddItem(
    void* pScreen, TItemHandle nItem,
    std::uint32_t nOptionIndex)
{
    if (nItem >= m_nItemCount)
    {
        return false;
    }
    using TAllocate = void*(CPA_CDECL*)(std::size_t nSize);
    using TConstruct = void*(CPA_THISCALL*)(
        void* pOption, std::uint32_t nIconHash,
        std::uint32_t nLanguageHash,
        std::uint32_t nAuxiliaryHash);
    using TAddOption = void*(CPA_THISCALL*)(
        void* pScreen, void* pOption);
    using TSetTexture = void(CPA_CDECL*)(
        void* pObject, std::uint32_t nTextureHash);
    const auto pAllocate = RebasedFunction<TAllocate>(
        game::address::function::GameAllocate);
    const auto pConstruct = RebasedFunction<TConstruct>(
        game::address::function::ConstructIconOption);
    const auto pAddOption = RebasedFunction<TAddOption>(
        game::address::function::IconScrollerAddOption);
    const auto pSetTexture = RebasedFunction<TSetTexture>(
        game::address::function::FEngSetObjectTexture);
    if (!IsExecutableFunction(
            reinterpret_cast<const void*>(pAllocate)) ||
        !IsExecutableFunction(
            reinterpret_cast<const void*>(pConstruct)) ||
        !IsExecutableFunction(
            reinterpret_cast<const void*>(pAddOption)) ||
        !IsExecutableFunction(
            reinterpret_cast<const void*>(pSetTexture)))
    {
        return false;
    }
    const auto& descriptor = m_items[nItem].descriptor;
    void* pOption = pAllocate(game::layout::IconOptionSize);
    if (!pOption)
    {
        return false;
    }
    pOption = pConstruct(
        pOption, descriptor.nIconHash,
        descriptor.nLanguageHash,
        descriptor.nAuxiliaryHash);
    if (!GameMemory::IsReadable(
            pOption, game::layout::IconOptionSize))
    {
        return false;
    }
    *reinterpret_cast<void***>(pOption) =
        m_optionVTable.data();
    void* const pBoundObject = pAddOption(pScreen, pOption);
    if (!pBoundObject)
    {
        static constexpr std::size_t kLineCapacity = 128;
        char szLine[kLineCapacity]{};
        wsprintfA(
            szLine,
            "MainMenu item '%s' rejected: option_%u absent",
            descriptor.szId,
            static_cast<unsigned>(nOptionIndex));
        Log(szLine);
        return false;
    }
    pSetTexture(pBoundObject, descriptor.nIconHash);
    m_items[nItem].pOption = pOption;
    if (descriptor.nInsertAfterIconHash != 0u &&
        !PlaceItemAfterAnchor(nItem))
    {
        static constexpr std::size_t kLineCapacity = 160;
        char szLine[kLineCapacity]{};
        wsprintfA(
            szLine,
            "MainMenu item '%s' could not find ordering anchor %08X; keeping append order",
            descriptor.szId,
            static_cast<unsigned>(
                descriptor.nInsertAfterIconHash));
        Log(szLine);
    }
    return true;
}

bool CMainMenuFramework::PlaceItemAfterAnchor(
    TItemHandle nItem)
{
    if (nItem >= m_nItemCount ||
        !GameMemory::IsReadable(
            m_items[nItem].pOption,
            game::layout::IconOptionSize))
    {
        return false;
    }
    const std::uint32_t nAnchorHash =
        m_items[nItem].descriptor.nInsertAfterIconHash;
    if (nAnchorHash == 0u)
    {
        return true;
    }

    // Items sharing an anchor retain registration order: each later item is
    // placed after the last earlier item already attached to that anchor.
    void* pAnchorOption = nullptr;
    for (std::uint32_t nPreviousItem = 0u;
         nPreviousItem < nItem; ++nPreviousItem)
    {
        const auto& previous = m_items[nPreviousItem];
        if (previous.descriptor.nInsertAfterIconHash == nAnchorHash &&
            GameMemory::IsReadable(
                previous.pOption,
                game::layout::IconOptionSize))
        {
            pAnchorOption = previous.pOption;
        }
    }

    auto* const pItemLink =
        reinterpret_cast<std::uint8_t*>(
            m_items[nItem].pOption) +
        game::layout::IconOptionNextLink;
    if (!pAnchorOption)
    {
        void* pProbeLink = pItemLink;
        for (std::uint32_t nProbe = 0u;
             nProbe < kMaximumMainMenuOptionIndex;
             ++nProbe)
        {
            pProbeLink = game::Field<void*>(pProbeLink, 0u);
            if (pProbeLink == pItemLink ||
                !GameMemory::IsReadable(
                    pProbeLink, game::layout::IntrusiveListLinkSize))
            {
                break;
            }
            auto* const pProbeOption =
                static_cast<std::uint8_t*>(pProbeLink) -
                game::layout::IconOptionNextLink;
            if (GameMemory::IsReadable(
                    pProbeOption,
                    game::layout::IconOptionSize) &&
                game::Field<std::uint32_t>(
                    pProbeOption,
                    game::layout::IconOptionIconHash) ==
                    nAnchorHash)
            {
                pAnchorOption = pProbeOption;
                break;
            }
        }
    }
    if (!pAnchorOption)
    {
        return false;
    }

    auto* const pAnchorLink =
        reinterpret_cast<std::uint8_t*>(pAnchorOption) +
        game::layout::IconOptionNextLink;
    void* const pFirstAfterAnchor =
        game::Field<void*>(pAnchorLink, 0u);
    if (pFirstAfterAnchor == pItemLink)
    {
        return true;
    }
    if (!GameMemory::IsReadable(
            pFirstAfterAnchor, game::layout::IntrusiveListLinkSize))
    {
        return false;
    }

    // Verify that the appended item is reachable after the anchor and rotate
    // the already-assigned carousel coordinates over the same segment. This
    // preserves one coordinate per logical slot even on controllers which
    // do not recompute +0x14 during their finalization pass.
    bool bItemReachable = false;
    void* pProbeLink = pFirstAfterAnchor;
    for (std::uint32_t nProbe = 0u;
         nProbe < kMaximumMainMenuOptionIndex;
         ++nProbe)
    {
        if (pProbeLink == pItemLink)
        {
            bItemReachable = true;
            break;
        }
        if (!GameMemory::IsReadable(
                pProbeLink, game::layout::IntrusiveListLinkSize))
        {
            break;
        }
        pProbeLink = game::Field<void*>(pProbeLink, 0u);
    }
    if (!bItemReachable)
    {
        return false;
    }

    auto* const pFirstOption =
        static_cast<std::uint8_t*>(pFirstAfterAnchor) -
        game::layout::IconOptionNextLink;
    if (!GameMemory::IsReadable(
            pFirstOption, game::layout::IconOptionSize))
    {
        return false;
    }
    const float fItemPosition = game::Field<float>(
        pFirstOption,
        game::layout::IconOptionCarouselPosition);
    pProbeLink = pFirstAfterAnchor;
    while (pProbeLink != pItemLink)
    {
        void* const pNextLink =
            game::Field<void*>(pProbeLink, 0u);
        auto* const pProbeOption =
            static_cast<std::uint8_t*>(pProbeLink) -
            game::layout::IconOptionNextLink;
        auto* const pNextOption =
            static_cast<std::uint8_t*>(pNextLink) -
            game::layout::IconOptionNextLink;
        if (!GameMemory::IsReadable(
                pProbeOption, game::layout::IconOptionSize) ||
            !GameMemory::IsReadable(
                pNextOption, game::layout::IconOptionSize))
        {
            return false;
        }
        game::Field<float>(
            pProbeOption,
            game::layout::IconOptionCarouselPosition) =
            game::Field<float>(
                pNextOption,
                game::layout::IconOptionCarouselPosition);
        pProbeLink = pNextLink;
    }
    game::Field<float>(
        m_items[nItem].pOption,
        game::layout::IconOptionCarouselPosition) =
        fItemPosition;

    void* const pItemPrevious =
        game::Field<void*>(pItemLink, sizeof(void*));
    void* const pItemNext =
        game::Field<void*>(pItemLink, 0u);
    if (!GameMemory::IsReadable(
            pItemPrevious, game::layout::IntrusiveListLinkSize) ||
        !GameMemory::IsReadable(
            pItemNext, game::layout::IntrusiveListLinkSize))
    {
        return false;
    }
    game::Field<void*>(pItemPrevious, 0u) = pItemNext;
    game::Field<void*>(pItemNext, sizeof(void*)) = pItemPrevious;
    game::Field<void*>(pAnchorLink, 0u) = pItemLink;
    game::Field<void*>(pItemLink, sizeof(void*)) = pAnchorLink;
    game::Field<void*>(pItemLink, 0u) = pFirstAfterAnchor;
    game::Field<void*>(pFirstAfterAnchor, sizeof(void*)) = pItemLink;

    static constexpr std::size_t kLineCapacity = 160;
    char szLine[kLineCapacity]{};
    wsprintfA(
        szLine,
        "MainMenu item '%s' placed after icon %08X before finalization",
        m_items[nItem].descriptor.szId,
        static_cast<unsigned>(nAnchorHash));
    Log(szLine);
    return true;
}

bool CMainMenuFramework::ReplaceMainMenuVTable(void* pScreen)
{
    auto** const pCurrentVTable =
        *reinterpret_cast<void***>(pScreen);
    if (!GameMemory::IsReadable(
            pCurrentVTable,
            kScreenVirtualCount * sizeof(void*)))
    {
        return false;
    }
    for (std::size_t nSlot = 0u;
         nSlot < kScreenVirtualCount; ++nSlot)
    {
        if (!IsExecutableFunction(pCurrentVTable[nSlot]))
        {
            return false;
        }
        m_mainMenuVTable[nSlot] = pCurrentVTable[nSlot];
    }
    m_pPreviousNotify = reinterpret_cast<TScreenNotify>(
        m_mainMenuVTable[kNotifySlot]);
    m_pPreviousRefresh = reinterpret_cast<TScreenRefresh>(
        m_mainMenuVTable[kRefreshSlot]);
    m_mainMenuVTable[kNotifySlot] =
        reinterpret_cast<void*>(&NotifyMainMenu);
    m_mainMenuVTable[kRefreshSlot] =
        reinterpret_cast<void*>(&RefreshMainMenu);
    *reinterpret_cast<void***>(pScreen) =
        m_mainMenuVTable.data();

    auto* const pController =
        reinterpret_cast<std::uint8_t*>(pScreen) +
        game::layout::IconScrollerController;
    auto** const pCurrentControllerVTable =
        *reinterpret_cast<void***>(pController);
    if (!GameMemory::IsReadable(
            pCurrentControllerVTable,
            kControllerVirtualCount * sizeof(void*)))
    {
        return false;
    }
    for (std::size_t nSlot = 0u;
         nSlot < kControllerVirtualCount; ++nSlot)
    {
        if (!IsExecutableFunction(
                pCurrentControllerVTable[nSlot]))
        {
            return false;
        }
        m_controllerVTable[nSlot] =
            pCurrentControllerVTable[nSlot];
    }
    m_pPreviousControllerTick =
        reinterpret_cast<TControllerTick>(
            m_controllerVTable[kControllerTickSlot]);
    m_controllerVTable[kControllerTickSlot] =
        reinterpret_cast<void*>(&TickMainMenuController);
    *reinterpret_cast<void***>(pController) =
        m_controllerVTable.data();
    return true;
}

std::uint32_t CMainMenuFramework::OnReactCustomItem(
    void* pOption, const char* szPackageName,
    std::uint32_t nMessage, void* pObject,
    std::uint32_t nParam1, std::uint32_t nParam2)
{
    const TItemHandle nItem = FindItem(pOption);
    if (nItem != InvalidItem &&
        nMessage == game::feng_message::ButtonPressed)
    {
        ActivateItem(
            nItem, pOption, szPackageName,
            nMessage, pObject, nParam1, nParam2);
    }
    return 0u;
}

void CMainMenuFramework::OnMainMenuNotify(
    void* pScreen, std::uint32_t nMessage,
    void* pObject, std::uint32_t nParam1,
    std::uint32_t nParam2)
{
    void* pCurrentOption = nullptr;
    if (GameMemory::IsReadable(
            pScreen,
            game::layout::IconScrollerCurrentOption +
                sizeof(void*)))
    {
        pCurrentOption = game::Field<void*>(
            pScreen,
            game::layout::IconScrollerCurrentOption);
    }
    const TItemHandle nSelectedItem = FindItem(pCurrentOption);
    const bool bAccept =
        nMessage == game::feng_message::PadAccept ||
        nMessage == game::feng_message::ButtonPressed;
    bool bConsumed = false;
    if (bAccept && nSelectedItem != InvalidItem)
    {
        bConsumed = ActivateItem(
            nSelectedItem, pCurrentOption,
            game::Field<const char*>(
                pScreen,
                game::layout::FrontendScreenPackageName),
            nMessage, pObject, nParam1, nParam2);
    }
    DispatchNotifications(
        ENotifyPhase::BeforeNative,
        pScreen, nMessage, pObject,
        nParam1, nParam2, nSelectedItem);
    // A blocked action must not reach IconScrollerMenu::Notify: its native
    // BUTTON_PRESSED path disables input and starts the menu exit animation.
    if (!bConsumed && m_pPreviousNotify)
    {
        m_pPreviousNotify(
            pScreen, nMessage, pObject,
            nParam1, nParam2);
    }
    RefreshPresentations(pScreen);
    DispatchNotifications(
        ENotifyPhase::AfterNative,
        pScreen, nMessage, pObject,
        nParam1, nParam2, nSelectedItem);
}

void CMainMenuFramework::DispatchNotifications(
    ENotifyPhase ePhase, void* pScreen,
    std::uint32_t nMessage, void* pObject,
    std::uint32_t nParam1, std::uint32_t nParam2,
    TItemHandle nSelectedItem)
{
    for (std::uint32_t nItem = 0u;
         nItem < m_nItemCount; ++nItem)
    {
        const auto& descriptor = m_items[nItem].descriptor;
        if (!descriptor.pNotify)
        {
            continue;
        }
        SNotification notification{};
        notification.nItem = nItem;
        notification.ePhase = ePhase;
        notification.pScreen = pScreen;
        notification.nMessage = nMessage;
        notification.pObject = pObject;
        notification.nParam1 = nParam1;
        notification.nParam2 = nParam2;
        notification.bCustomItemSelected =
            nSelectedItem != InvalidItem;
        notification.bThisItemSelected =
            nSelectedItem == nItem;
        descriptor.pNotify(
            descriptor.pContext, notification);
    }
}

bool CMainMenuFramework::ActivateItem(
    TItemHandle nItem, void* pOption,
    const char* szPackageName,
    std::uint32_t nMessage, void* pObject,
    std::uint32_t nParam1, std::uint32_t nParam2)
{
    if (nItem >= m_nItemCount ||
        !m_items[nItem].descriptor.pActivate)
    {
        return false;
    }
    SAction action{};
    action.nItem = nItem;
    action.pOption = pOption;
    action.szPackageName = szPackageName;
    action.nMessage = nMessage;
    action.pObject = pObject;
    action.nParam1 = nParam1;
    action.nParam2 = nParam2;
    const auto& descriptor = m_items[nItem].descriptor;
    return descriptor.pActivate(
        descriptor.pContext, action);
}

void CMainMenuFramework::OnMainMenuRefresh(void* pScreen)
{
    if (m_pPreviousRefresh)
    {
        m_pPreviousRefresh(pScreen);
    }
    RefreshPresentations(pScreen);
}

void CMainMenuFramework::OnMainMenuControllerTick(
    void* pController)
{
    if (m_pPreviousControllerTick)
    {
        m_pPreviousControllerTick(pController);
    }
    auto* const pScreen =
        reinterpret_cast<std::uint8_t*>(pController) -
        game::layout::IconScrollerController;
    if (pScreen == m_pActiveMainMenuScreen)
    {
        RefreshPresentations(pScreen);
    }
}

void CMainMenuFramework::RefreshPresentations(void* pScreen)
{
    using TSetTexture = void(CPA_CDECL*)(
        void* pObject, std::uint32_t nTextureHash);
    using TGetTextureInfo = void*(CPA_CDECL*)(
        std::uint32_t nTextureHash,
        int nReturnDefault,
        int nIncludeUnloadedTextures);
    using TSetText = int(CPA_CDECL*)(
        const char* szPackageName, void* pText,
        const char* szFormat, ...);
    const auto pSetTexture = RebasedFunction<TSetTexture>(
        game::address::function::FEngSetObjectTexture);
    const auto pGetTextureInfo = RebasedFunction<TGetTextureInfo>(
        game::address::function::GetTextureInfo);
    const auto pSetText = RebasedFunction<TSetText>(
        game::address::function::FEngSetFormattedText);
    void* pCurrentOption = nullptr;
    void* pText = nullptr;
    const char* szPackageName = nullptr;
    if (GameMemory::IsReadable(
            pScreen, game::layout::UIMainSize))
    {
        pCurrentOption = game::Field<void*>(
            pScreen,
            game::layout::IconScrollerCurrentOption);
        pText = game::Field<void*>(
            pScreen,
            game::layout::IconScrollerPrimaryText);
        szPackageName = game::Field<const char*>(
            pScreen,
            game::layout::FrontendScreenPackageName);
    }

    for (std::uint32_t nItem = 0u;
         nItem < m_nItemCount; ++nItem)
    {
        auto& item = m_items[nItem];
        if (!GameMemory::IsReadable(
                item.pOption,
                game::layout::IconOptionSize))
        {
            continue;
        }
        void* const pBoundObject = game::Field<void*>(
            item.pOption,
            game::layout::IconOptionBoundObject);
        if (GameMemory::IsReadable(
                pBoundObject, game::layout::FEObjectSize) &&
            IsExecutableFunction(
                reinterpret_cast<const void*>(pSetTexture)))
        {
            if (!item.bTextureResolved &&
                item.nTextureResolvePolls != 0u &&
                IsExecutableFunction(
                    reinterpret_cast<const void*>(pGetTextureInfo)))
            {
                --item.nTextureResolvePolls;
                void* const pTexture = pGetTextureInfo(
                    item.descriptor.nIconHash, 0, 0);
                if (GameMemory::IsReadable(pTexture, game::layout::TextureInfoSize) &&
                    game::Field<std::uint32_t>(
                        pTexture, game::layout::TextureInfoNameHash) ==
                        item.descriptor.nIconHash)
                {
                    item.bTextureResolved = true;
                    item.bTextureUnavailableLogged = false;
                    pSetTexture(pBoundObject, 0u);
                    pSetTexture(
                        pBoundObject,
                        item.descriptor.nIconHash);
                }
                else if (item.nTextureResolvePolls == 0u &&
                         !item.bTextureUnavailableLogged)
                {
                    static constexpr std::size_t kLineCapacity = 160;
                    char szLine[kLineCapacity]{};
                    wsprintfA(
                        szLine,
                        "MainMenu texture for '%s' did not reach loaded TPK registry",
                        item.descriptor.szId);
                    Log(szLine);
                    item.bTextureUnavailableLogged = true;
                }
            }
            pSetTexture(
                pBoundObject,
                item.descriptor.nIconHash);
        }

        if (pCurrentOption != item.pOption ||
            !item.descriptor.szSelectedLabel ||
            !GameMemory::IsReadable(
                pText,
                game::layout::FEObjectRenderState + sizeof(void*)) ||
            !GameMemory::IsReadable(
                szPackageName, sizeof(kMainMenuPackage)) ||
            !IsExecutableFunction(
                reinterpret_cast<const void*>(pSetText)))
        {
            continue;
        }
        pSetText(
            szPackageName, pText, "%s",
            item.descriptor.szSelectedLabel);
        if (!item.bPresentationLogged)
        {
            static constexpr std::size_t kLineCapacity = 160;
            char szLine[kLineCapacity]{};
            wsprintfA(
                szLine,
                "MainMenu custom item '%s' selected with native presentation",
                item.descriptor.szId);
            Log(szLine);
            item.bPresentationLogged = true;
        }
    }
}

void CMainMenuFramework::OnTextureResourceReady(
    std::uint32_t nTextureHash)
{
    for (std::uint32_t nItem = 0u;
         nItem < m_nItemCount; ++nItem)
    {
        auto& item = m_items[nItem];
        if (item.descriptor.nIconHash == nTextureHash)
        {
            item.bTextureResolved = false;
            item.bTextureUnavailableLogged = false;
            item.nTextureResolvePolls = kTextureResolvePollLimit;
        }
    }
    if (GameMemory::IsReadable(
            m_pActiveMainMenuScreen,
            game::layout::UIMainSize))
    {
        RefreshPresentations(m_pActiveMainMenuScreen);
    }
}

CMainMenuFramework::TItemHandle
CMainMenuFramework::FindItem(void* pOption) const
{
    for (std::uint32_t nItem = 0u;
         nItem < m_nItemCount; ++nItem)
    {
        if (m_items[nItem].pOption == pOption && pOption)
        {
            return nItem;
        }
    }
    return InvalidItem;
}

bool CMainMenuFramework::IsItemOption(
    TItemHandle nItem, void* pOption) const
{
    return nItem < m_nItemCount && pOption &&
        m_items[nItem].pOption == pOption;
}

void* CMainMenuFramework::ItemOption(TItemHandle nItem) const
{
    return nItem < m_nItemCount
        ? m_items[nItem].pOption
        : nullptr;
}

void CMainMenuFramework::Log(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

} // namespace cpa::nfs
