#include "game/game.hpp"
#include "platform/logger.hpp"
#include "ui/controls/icon_scroller_controller.hpp"
#include "ui/controls/icon_scroller.hpp"
#include "ui/feng/frontend_screen.hpp"
#include "resource/texture_info.hpp"
#include "ui/feng/feng_manager.hpp"
#include "ui/frontend/main_menu_framework.hpp"
#include "platform/sdk.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <algorithm>

#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
namespace
{
constexpr unsigned kTextureResolvePollLimit = 600u;

constexpr char kMainMenuPackage[] = "MainMenu.fng";
constexpr char kMainMenuObjectFormat[] = "option_%u";
constexpr std::uint32_t kMaximumMainMenuOptionIndex = 64u;
constexpr std::size_t kFactoryRecordSize = 8u;
constexpr std::size_t kFactoryNameOffset = 0u;
constexpr std::size_t kFactoryFunctionOffset = 4u;
constexpr std::size_t kScreenVirtualCount = mw05::slot::FrontendScreenVirtualCount;
constexpr std::size_t kControllerVirtualCount = mw05::slot::FrontendControllerVirtualCount;
constexpr std::size_t kNotifySlot = 1u;
constexpr std::size_t kRefreshSlot = 3u;
constexpr std::size_t kControllerTickSlot = 1u;

bool PatchRelativeCall(std::uintptr_t nPreferredAddress, const void* pReplacement, void** ppPreviousTarget)
{
    auto* const pCall = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(nPreferredAddress));
    if (!GameMemory::IsReadable(pCall, x86::RelativeBranchSize) || pCall[0] != x86::CallRelative || !pReplacement || !
        ppPreviousTarget)
    {
        return false;
    }
    std::int32_t nCurrentDisplacement = 0;
    std::memcpy(&nCurrentDisplacement, pCall + 1u, sizeof(nCurrentDisplacement));
    void* const pPreviousTarget = pCall + x86::RelativeBranchSize + nCurrentDisplacement;
    if (!GameMemory::IsExecutableAddress(pPreviousTarget))
    {
        return false;
    }
    const std::intptr_t nReplacementDisplacement =
    reinterpret_cast<std::intptr_t>(pReplacement) - reinterpret_cast<std::intptr_t>(pCall + x86::RelativeBranchSize);
    if (nReplacementDisplacement < INT32_MIN || nReplacementDisplacement > INT32_MAX)
    {
        return false;
    }
    const auto nNewDisplacement = static_cast<std::int32_t>(nReplacementDisplacement);
    DWORD nOldProtection = 0;
    if (!VirtualProtect(pCall, x86::RelativeBranchSize, PAGE_EXECUTE_READWRITE, &nOldProtection))
    {
        return false;
    }
    std::memcpy(pCall + 1u, &nNewDisplacement, sizeof(nNewDisplacement));
    DWORD nIgnoredProtection = 0;
    VirtualProtect(pCall, x86::RelativeBranchSize, nOldProtection, &nIgnoredProtection);
    FlushInstructionCache(GetCurrentProcess(), pCall, x86::RelativeBranchSize);
    *ppPreviousTarget = pPreviousTarget;
    return true;
}
} // namespace

CMainMenuFramework::SItemSnapshot::SItemSnapshot(const SItemDescriptor& descriptor) :
    id(descriptor.szId ? descriptor.szId : ""),
    selectedLabel(descriptor.szSelectedLabel ? descriptor.szSelectedLabel : ""),
    hasSelectedLabel(descriptor.szSelectedLabel != nullptr),
    nIconHash(descriptor.nIconHash),
    nLanguageHash(descriptor.nLanguageHash),
    nAuxiliaryHash(descriptor.nAuxiliaryHash),
    nInsertAfterIconHash(descriptor.nInsertAfterIconHash),
    pContext(descriptor.pContext),
    pActivate(descriptor.pActivate),
    pNotify(descriptor.pNotify),
    pSelectedLabel(descriptor.pSelectedLabel)
{
}

CMainMenuFramework::SItemDescriptor CMainMenuFramework::SItemSnapshot::GetDescriptor() const
{
    SItemDescriptor descriptor{};
    descriptor.szId = id.c_str();
    descriptor.szSelectedLabel = hasSelectedLabel ? selectedLabel.c_str() : nullptr;
    descriptor.nIconHash = nIconHash;
    descriptor.nLanguageHash = nLanguageHash;
    descriptor.nAuxiliaryHash = nAuxiliaryHash;
    descriptor.nInsertAfterIconHash = nInsertAfterIconHash;
    descriptor.pContext = pContext;
    descriptor.pActivate = pActivate;
    descriptor.pNotify = pNotify;
    descriptor.pSelectedLabel = pSelectedLabel;
    return descriptor;
}

bool CMainMenuFramework::RegisterItem(const SItemDescriptor& descriptor, TItemHandle* pHandle)
{
    if (pHandle)
    {
        *pHandle = InvalidItem;
    }
    if (!ValidateDescriptor(descriptor))
    {
        return false;
    }
    for (std::uint32_t i = 0; i < MaximumItems; ++i)
    {
        auto& item = m_registeredItems[i];
        // Retire exhausted slots instead of wrapping a generation onto an old handle.
        if (item.occupied || item.generation >= InvalidItem / MaximumItems)
        {
            continue;
        }
        item.snapshot = SItemSnapshot(descriptor);
        item.occupied = true;
        item.registrationOrder = ++m_registryRevision;
        ++m_nRegisteredCount;
        if (pHandle)
        {
            *pHandle = item.generation * MaximumItems + i;
        }
        m_nPendingInitialButton = 0u;
        m_pendingFocusItem = InvalidItem;
        return true;
    }
    return false;
}

bool CMainMenuFramework::ReadItem(TItemHandle handle, SItemSnapshot& snapshot) const
{
    snapshot = {};
    if (!IsRegisteredHandle(handle))
    {
        return false;
    }
    snapshot = m_registeredItems[handle % MaximumItems].snapshot;
    return true;
}

bool CMainMenuFramework::UpdateItem(TItemHandle handle, const SItemDescriptor& descriptor)
{
    if (!IsRegisteredHandle(handle) || !ValidateDescriptor(descriptor, handle))
    {
        return false;
    }
    m_registeredItems[handle % MaximumItems].snapshot = SItemSnapshot(descriptor);
    ++m_registryRevision;
    // Changing the ordering anchor can also invalidate another item's saved index.
    m_nPendingInitialButton = 0u;
    m_pendingFocusItem = InvalidItem;
    return true;
}

bool CMainMenuFramework::UnregisterItem(TItemHandle handle)
{
    if (!IsRegisteredHandle(handle))
    {
        return false;
    }
    auto& item = m_registeredItems[handle % MaximumItems];
    item.occupied = false;
    item.snapshot = {};
    ++item.generation;
    --m_nRegisteredCount;
    ++m_registryRevision;
    m_nPendingInitialButton = 0u;
    m_pendingFocusItem = InvalidItem;
    return true;
}

bool CMainMenuFramework::Install(TLog pLog, TEnsureResources pEnsureResources)
{
    if (m_bInstalled)
    {
        return s_pInstance == this;
    }
    if (m_nRegisteredCount == 0u)
    {
        return false;
    }
    m_pLog = pLog;
    m_pEnsureResources = pEnsureResources;

    auto* const pRecord = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        mw05::address::global::FEngScreenFactoryTableBegin
    ));
    if (!GameMemory::IsReadable(pRecord, kFactoryRecordSize))
    {
        NFSLogWarning("MainMenu framework unavailable: factory record unreadable");
        return false;
    }
    const auto* const szPackageName = *reinterpret_cast<const char* const*>(pRecord + kFactoryNameOffset);
    if (!GameMemory::IsReadable(szPackageName, sizeof(kMainMenuPackage)) || std::memcmp(
            szPackageName,
            kMainMenuPackage,
            sizeof(kMainMenuPackage)
        ) != 0)
    {
        NFSLogWarning("MainMenu framework unavailable: registry signature mismatch");
        return false;
    }

    auto* const pFactoryField = reinterpret_cast<TScreenFactory*>(pRecord + kFactoryFunctionOffset);
    const TScreenFactory pCurrentFactory = *pFactoryField;
    if (pCurrentFactory == &CreateMainMenu)
    {
        return s_pInstance == this;
    }
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(pCurrentFactory)))
    {
        NFSLogWarning("MainMenu framework unavailable: active factory is invalid");
        return false;
    }
    const auto pDestructor = reinterpret_cast<void*>(GameMemory::Rebase(
        mw05::address::function::DestroyMainMenuIconOption
    ));
    if (!GameMemory::IsExecutableAddress(pDestructor))
    {
        NFSLogWarning("MainMenu framework unavailable: IconOption destructor invalid");
        return false;
    }
    m_optionVTable[0] = pDestructor;
    m_optionVTable[1] = reinterpret_cast<void*>(&ReactCustomItem);
    m_pPreviousFactory = pCurrentFactory;
    s_pInstance = this;

    DWORD nOldProtection = 0;
    if (!VirtualProtect(pFactoryField, sizeof(*pFactoryField), PAGE_READWRITE, &nOldProtection))
    {
        s_pInstance = nullptr;
        m_pPreviousFactory = nullptr;
        NFSLogWarning("MainMenu framework unavailable: factory record protected");
        return false;
    }
    *pFactoryField = &CreateMainMenu;
    DWORD nIgnoredProtection = 0;
    VirtualProtect(pFactoryField, sizeof(*pFactoryField), nOldProtection, &nIgnoredProtection);
    FlushInstructionCache(GetCurrentProcess(), pFactoryField, sizeof(*pFactoryField));

    if (!InstallNativeBuildHooks())
    {
        DWORD nRollbackProtection = 0;
        if (VirtualProtect(pFactoryField, sizeof(*pFactoryField), PAGE_READWRITE, &nRollbackProtection))
        {
            *pFactoryField = pCurrentFactory;
            DWORD nIgnored = 0;
            VirtualProtect(pFactoryField, sizeof(*pFactoryField), nRollbackProtection, &nIgnored);
        }
        s_pInstance = nullptr;
        m_pPreviousFactory = nullptr;
        NFSLogError("MainMenu framework unavailable: native build hooks failed");
        return false;
    }
    m_bInstalled = true;
    static constexpr std::size_t kLineCapacity = 128;
    char szLine[kLineCapacity]{};
    wsprintfA(
        szLine,
        "MainMenu framework installed with %u registered item(s)",
        static_cast<unsigned>(m_nRegisteredCount)
    );
    NFSLog(szLine);
    return true;
}

bool CMainMenuFramework::PreparePackageSlots(void* pPackage)
{
    if (!m_bInstalled)
    {
        return false;
    }
    if (!IsRegisteredHandle(m_pendingFocusItem))
    {
        m_nPendingInitialButton = 0u;
    }
    if (m_nPendingInitialButton != 0u)
    {
        using TSetLastButton = void(NFSMOD_CDECL*)(const char* szPackageName, std::uint32_t nButton);
        const auto pSetLastButton = GameMemory::GetRebasedFunction<TSetLastButton>(
            mw05::address::function::SetFEngPackageLastButton
        );
        const auto* const szPackageName = GameMemory::IsReadable(
                                              pPackage,
                                              mw05::layout::FEPackageName + sizeof(const char*)
                                          )
                                              ? FEPackageView(static_cast<native::FEPackage*>(pPackage)).GetName()
                                              : nullptr;
        if (GameMemory::IsReadable(szPackageName, sizeof(kMainMenuPackage)) && GameMemory::IsExecutableAddress(
                reinterpret_cast<const void*>(pSetLastButton)
            ))
        {
            pSetLastButton(szPackageName, m_nPendingInitialButton);
            m_nPendingInitialButton = 0u;
            m_pendingFocusItem = InvalidItem;
            NFSLog("MainMenu framework restored custom-item focus through native last-button state");
        }
    }
    for (std::uint32_t nItem = 0u; nItem < m_nRegisteredCount; ++nItem)
    {
        if (!PrepareNextPackageSlot(pPackage))
        {
            static constexpr std::size_t kLineCapacity = 128;
            char szLine[kLineCapacity]{};
            wsprintfA(szLine, "MainMenu framework failed to reserve slot for item %u", static_cast<unsigned>(nItem));
            NFSLog(szLine);
            return false;
        }
    }
    return true;
}

bool CMainMenuFramework::RememberItemFocusForNextStartup(TItemHandle nItem)
{
    const auto index = FindActiveIndex(nItem);
    if (m_registryRevision != m_activeRevision || !IsRegisteredHandle(nItem) || index == InvalidItem || !
        GameMemory::IsReadable(m_pActiveMainMenuScreen, mw05::layout::UIMainSize) || IconScrollerView(
            m_pActiveMainMenuScreen
        ).GetCurrentOption().GetNativeObject() != m_items[index].pOption)
    {
        return false;
    }
    std::uint32_t nButton = 0;
    if (!IconScrollerControllerView::CreateFromScreen(m_pActiveMainMenuScreen).ReadCurrentIndex(nButton))
    {
        return false;
    }
    if (nButton == 0u || nButton > UINT8_MAX)
    {
        return false;
    }
    m_nPendingInitialButton = nButton;
    m_pendingFocusItem = nItem;
    return true;
}

void CMainMenuFramework::RefreshTexturePresentation(std::uint32_t nTextureHash)
{
    for (std::uint32_t nItem = 0u; nItem < m_nItemCount; ++nItem)
    {
        auto& item = m_items[nItem];
        if (item.snapshot.nIconHash == nTextureHash)
        {
            item.bTextureResolved = false;
            item.bTextureUnavailableLogged = false;
            item.nTextureResolvePolls = kTextureResolvePollLimit;
        }
    }
    if (GameMemory::IsReadable(m_pActiveMainMenuScreen, mw05::layout::UIMainSize))
    {
        RefreshPresentations(m_pActiveMainMenuScreen);
    }
}

bool CMainMenuFramework::IsItemOption(TItemHandle nItem, native::IconOption* pOption) const
{
    const auto index = FindActiveIndex(nItem);
    return index != InvalidItem && pOption && m_items[index].pOption == pOption;
}

native::IconOption* CMainMenuFramework::GetItemOption(TItemHandle nItem) const
{
    const auto index = FindActiveIndex(nItem);
    return index != InvalidItem ? m_items[index].pOption : nullptr;
}

bool CMainMenuFramework::ValidateDescriptor(const SItemDescriptor& descriptor, TItemHandle except) const
{
    if (!descriptor.szId || !descriptor.szId[0] || !descriptor.nIconHash || !descriptor.pActivate)
    {
        return false;
    }
    // Existing log buffers are fixed-size; keep ids bounded and reject rather
    // than truncate identities. Label strings themselves are dynamically owned.
    if (std::strlen(descriptor.szId) > 63u)
    {
        return false;
    }
    for (std::uint32_t i = 0; i < MaximumItems; ++i)
    {
        const auto& item = m_registeredItems[i];
        if (item.occupied && item.generation * MaximumItems + i != except && lstrcmpiA(
                item.snapshot.id.c_str(),
                descriptor.szId
            ) == 0)
        {
            return false;
        }
    }
    return true;
}

bool CMainMenuFramework::IsRegisteredHandle(TItemHandle handle) const
{
    if (handle == InvalidItem)
    {
        return false;
    }
    const auto& item = m_registeredItems[handle % MaximumItems];
    return item.occupied && item.generation == handle / MaximumItems;
}

std::uint32_t CMainMenuFramework::FindActiveIndex(TItemHandle handle) const
{
    for (std::uint32_t i = 0; i < m_nItemCount; ++i)
    {
        if (m_items[i].handle == handle)
        {
            return i;
        }
    }
    return InvalidItem;
}

void CMainMenuFramework::SnapshotRegisteredItems()
{
    m_nItemCount = 0u;
    for (std::uint32_t i = 0; i < MaximumItems; ++i)
    {
        const auto& registration = m_registeredItems[i];
        if (!registration.occupied)
        {
            continue;
        }
        auto& active = m_items[m_nItemCount++];
        active = {};
        active.snapshot = registration.snapshot;
        active.handle = registration.generation * MaximumItems + i;
        active.registrationOrder = registration.registrationOrder;
        active.nTextureResolvePolls = kTextureResolvePollLimit;
    }
    for (std::uint32_t i = m_nItemCount; i < MaximumItems; ++i)
    {
        m_items[i] = {};
    }
    std::sort(
        m_items.begin(),
        m_items.begin() + m_nItemCount,
        [](const SRegisteredItem& a, const SRegisteredItem& b)
        {
            return a.registrationOrder < b.registrationOrder;
        }
    );
    m_activeRevision = m_registryRevision;
}

native::IconScroller* NFSMOD_CDECL CMainMenuFramework::CreateMainMenu(native::FEngScreenConstructorData* pConstructorData)
{
    return s_pInstance ? s_pInstance->OnCreateMainMenu(pConstructorData) : nullptr;
}

std::uint32_t NFSMOD_FASTCALL CMainMenuFramework::ReactCustomItem(
    native::IconOption* pOption,
    void*,
    const char* szPackageName,
    std::uint32_t nMessage,
    void* pObject,
    std::uint32_t nParam1,
    std::uint32_t nParam2
)
{
    return s_pInstance
               ? s_pInstance->OnReactCustomItem(pOption, szPackageName, nMessage, pObject, nParam1, nParam2)
               : 0u;
}

void NFSMOD_FASTCALL CMainMenuFramework::NotifyMainMenu(
    native::IconScroller* pScreen,
    void*,
    std::uint32_t nMessage,
    void* pObject,
    std::uint32_t nParam1,
    std::uint32_t nParam2
)
{
    if (s_pInstance)
    {
        s_pInstance->OnMainMenuNotify(pScreen, nMessage, pObject, nParam1, nParam2);
    }
}

void NFSMOD_FASTCALL CMainMenuFramework::RefreshMainMenu(native::IconScroller* pScreen, void*)
{
    if (s_pInstance)
    {
        s_pInstance->OnMainMenuRefresh(pScreen);
    }
}

void NFSMOD_FASTCALL CMainMenuFramework::TickMainMenuController(native::IconScrollerController* pController, void*)
{
    if (s_pInstance)
    {
        s_pInstance->OnMainMenuControllerTick(pController);
    }
}

void NFSMOD_FASTCALL CMainMenuFramework::BuildMainMenuOptions(native::IconScroller* pScreen, void*)
{
    if (s_pInstance)
    {
        s_pInstance->OnBuildMainMenuOptions(pScreen);
    }
}

bool NFSMOD_CDECL CMainMenuFramework::FinalizeMainMenuOptions(void* pPackageName)
{
    if (!s_pInstance || !s_pInstance->m_pPreviousGetLastButton)
    {
        return false;
    }
    s_pInstance->OnBeforeMainMenuFinalize(
        s_pInstance->m_pBuildingMainMenuScreen,
        static_cast<const char*>(pPackageName)
    );
    return s_pInstance->m_pPreviousGetLastButton(pPackageName);
}

bool CMainMenuFramework::InstallNativeBuildHooks()
{
    auto* const pBuildCall = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        mw05::address::callsite::UIMainBuildOptions
    ));
    auto* const pFinalizeCall = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        mw05::address::callsite::UIMainFinalizeOptions
    ));
    if (!GameMemory::IsReadable(pBuildCall, x86::RelativeBranchSize) || !
        GameMemory::IsReadable(pFinalizeCall, x86::RelativeBranchSize) || pBuildCall[0] !=
        mw05::profile::kExpectedUIMainBuildOptionsCall[0] || pFinalizeCall[0] != mw05::profile::kExpectedUIMainFinalizeOptionsCall[
            0])
    {
        return false;
    }
    const bool bStockBuildCall = std::memcmp(
                                     pBuildCall,
                                     mw05::profile::kExpectedUIMainBuildOptionsCall,
                                     sizeof(mw05::profile::kExpectedUIMainBuildOptionsCall)
                                 ) == 0;
    const bool bStockFinalizeCall = std::memcmp(
                                        pFinalizeCall,
                                        mw05::profile::kExpectedUIMainFinalizeOptionsCall,
                                        sizeof(mw05::profile::kExpectedUIMainFinalizeOptionsCall)
                                    ) == 0;

    void* pPreviousBuild = nullptr;
    if (!PatchRelativeCall(
        mw05::address::callsite::UIMainBuildOptions,
        reinterpret_cast<const void*>(&BuildMainMenuOptions),
        &pPreviousBuild
    ))
    {
        return false;
    }
    m_pPreviousBuildOptions = reinterpret_cast<TBuildOptions>(pPreviousBuild);

    void* pPreviousFinalize = nullptr;
    if (!PatchRelativeCall(
        mw05::address::callsite::UIMainFinalizeOptions,
        reinterpret_cast<const void*>(&FinalizeMainMenuOptions),
        &pPreviousFinalize
    ))
    {
        void* pIgnored = nullptr;
        PatchRelativeCall(mw05::address::callsite::UIMainBuildOptions, pPreviousBuild, &pIgnored);
        m_pPreviousBuildOptions = nullptr;
        return false;
    }
    m_pPreviousGetLastButton = reinterpret_cast<TGetLastButton>(pPreviousFinalize);
    if (!bStockBuildCall || !bStockFinalizeCall)
    {
        NFSLog("MainMenu framework chained an existing build hook");
    }
    return true;
}

bool CMainMenuFramework::PrepareNextPackageSlot(void* pPackage)
{
    using THash = std::uint32_t(NFSMOD_CDECL*)(const char* szText);
    const auto pHash = GameMemory::GetRebasedFunction<THash>(mw05::address::function::FEHashUpper);

    if (!GameMemory::IsReadable(pPackage, mw05::layout::FEPackageObjectTail + sizeof(void*)) || !
        GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(pHash)))
    {
        return false;
    }
    for (std::uint32_t nOptionIndex = 1u; nOptionIndex <= kMaximumMainMenuOptionIndex; ++nOptionIndex)
    {
        static constexpr std::size_t kObjectNameCapacity = 32;
        char szObjectName[kObjectNameCapacity]{};
        wsprintfA(szObjectName, kMainMenuObjectFormat, static_cast<unsigned>(nOptionIndex));
        if (!FEPackageView(static_cast<native::FEPackage*>(pPackage)).FindObject(pHash(szObjectName)).GetNativeObject())
        {
            return PreparePackageSlot(pPackage, nOptionIndex);
        }
    }
    return false;
}

bool CMainMenuFramework::PreparePackageSlot(void* pPackage, std::uint32_t nOptionIndex)
{
    if (!GameMemory::IsReadable(pPackage, mw05::layout::FEPackageObjectTail + sizeof(void*)))
    {
        return false;
    }
    const auto* const szPackageName = FEPackageView(static_cast<native::FEPackage*>(pPackage)).GetName();
    if (!GameMemory::IsReadable(szPackageName, sizeof(kMainMenuPackage)) || lstrcmpiA(szPackageName, kMainMenuPackage)
        != 0 || nOptionIndex < 1u || nOptionIndex > kMaximumMainMenuOptionIndex)
    {
        return false;
    }

    using THash = std::uint32_t(NFSMOD_CDECL*)(const char* szText);
    const auto pHash = GameMemory::GetRebasedFunction<THash>(mw05::address::function::FEHashUpper);

    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(pHash)))
    {
        return false;
    }

    static constexpr std::size_t kTargetNameCapacity = 32;
    char szTargetName[kTargetNameCapacity]{};
    wsprintfA(szTargetName, kMainMenuObjectFormat, static_cast<unsigned>(nOptionIndex));
    const std::uint32_t nTargetHash = pHash(szTargetName);
    if (FEPackageView(static_cast<native::FEPackage*>(pPackage)).FindObject(nTargetHash).GetNativeObject())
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
        wsprintfA(szSourceName, kMainMenuObjectFormat, static_cast<unsigned>(nSourceIndex));
        pCloneTarget = FEPackageView(static_cast<native::FEPackage*>(pPackage)).FindObject(pHash(szSourceName)).
        GetNativeObject();
    }
    if (!GameMemory::IsReadable(pCloneTarget, mw05::layout::FEObjectSize))
    {
        return false;
    }
    if (!FEPackageView(static_cast<native::FEPackage*>(pPackage)).CloneObjectAfter(
        FEObjectView(static_cast<native::FEObject*>(pCloneTarget)),
        nTargetHash
    ))
    {
        return false;
    }
    static constexpr std::size_t kLineCapacity = 160;
    char szLine[kLineCapacity]{};
    wsprintfA(
        szLine,
        "MainMenu framework linked option_%u from option_%u before Startup",
        static_cast<unsigned>(nOptionIndex),
        static_cast<unsigned>(nSourceIndex)
    );
    NFSLog(szLine);
    return true;
}

bool CMainMenuFramework::PrepareActivePackageSlot(std::uint32_t nOptionIndex)
{
    return PreparePackageSlot(FEngManagerView::Get().FindPackage(kMainMenuPackage).GetNativeObject(), nOptionIndex);
}

bool CMainMenuFramework::AddItem(native::IconScroller* pScreen, TItemHandle nItem, std::uint32_t nOptionIndex)
{
    if (nItem >= m_nItemCount)
    {
        return false;
    }
    using TAllocate = void*(NFSMOD_CDECL*)(std::size_t nSize);
    using TConstruct = void*(NFSMOD_THISCALL*)(
        native::IconOption* pOption,
        std::uint32_t nIconHash,
        std::uint32_t nLanguageHash,
        std::uint32_t nAuxiliaryHash
    );
    using TAddOption = void*(NFSMOD_THISCALL*)(native::IconScroller* pScreen, native::IconOption* pOption);
    using TSetTexture = void(NFSMOD_CDECL*)(void* pObject, std::uint32_t nTextureHash);
    const auto pAllocate = GameMemory::GetRebasedFunction<TAllocate>(mw05::address::function::GameAllocate);
    const auto pConstruct = GameMemory::GetRebasedFunction<TConstruct>(mw05::address::function::ConstructIconOption);
    const auto pAddOption = GameMemory::GetRebasedFunction<TAddOption>(mw05::address::function::IconScrollerAddOption);
    const auto pSetTexture = GameMemory::GetRebasedFunction<TSetTexture>(mw05::address::function::FEngSetObjectTexture);
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(pAllocate)) || !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(pConstruct)
        ) || !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(pAddOption)) || !
        GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(pSetTexture)))
    {
        return false;
    }
    const auto& descriptor = m_items[nItem].snapshot.GetDescriptor();
    native::IconOption* pOption = g_pGame->pUI->pControls->CreateMenuIconOption(
        descriptor.nIconHash,
        descriptor.nLanguageHash,
        descriptor.nAuxiliaryHash
    ).GetNativeObject();
    if (!pOption)
    {
        return false;
    }
    *reinterpret_cast<void***>(pOption) = m_optionVTable.data();
    void* const pBoundObject = IconScrollerView(pScreen).AddOption(IconOptionView(pOption)).GetNativeObject();
    if (!pBoundObject)
    {
        static constexpr std::size_t kLineCapacity = 128;
        char szLine[kLineCapacity]{};
        wsprintfA(
            szLine,
            "MainMenu item '%s' rejected: option_%u absent",
            descriptor.szId,
            static_cast<unsigned>(nOptionIndex)
        );
        NFSLog(szLine);
        return false;
    }
    FEObjectView(static_cast<native::FEObject*>(pBoundObject)).SetTexture(descriptor.nIconHash);
    m_items[nItem].pOption = pOption;
    if (descriptor.nInsertAfterIconHash != 0u && !PlaceItemAfterAnchor(nItem))
    {
        static constexpr std::size_t kLineCapacity = 160;
        char szLine[kLineCapacity]{};
        wsprintfA(
            szLine,
            "MainMenu item '%s' could not find ordering anchor %08X; keeping append order",
            descriptor.szId,
            static_cast<unsigned>(descriptor.nInsertAfterIconHash)
        );
        NFSLog(szLine);
    }
    return true;
}

bool CMainMenuFramework::PlaceItemAfterAnchor(TItemHandle nItem)
{
    if (nItem >= m_nItemCount || !GameMemory::IsReadable(m_items[nItem].pOption, mw05::layout::IconOptionSize))
    {
        return false;
    }
    const std::uint32_t nAnchorHash = m_items[nItem].snapshot.nInsertAfterIconHash;
    if (nAnchorHash == 0u)
    {
        return true;
    }

    // Items sharing an anchor retain registration order: each later item is
    // placed after the last earlier item already attached to that anchor.
    native::IconOption* pAnchorOption = nullptr;
    for (std::uint32_t nPreviousItem = 0u; nPreviousItem < nItem; ++nPreviousItem)
    {
        const auto& previous = m_items[nPreviousItem];
        if (previous.snapshot.nInsertAfterIconHash == nAnchorHash && GameMemory::IsReadable(
                previous.pOption,
                mw05::layout::IconOptionSize
            ))
        {
            pAnchorOption = previous.pOption;
        }
    }

    if (!pAnchorOption)
    {
        pAnchorOption = IconScrollerView::FindFrom(
            IconOptionView(m_items[nItem].pOption),
            nAnchorHash,
            kMaximumMainMenuOptionIndex
        ).GetNativeObject();
    }
    if (!pAnchorOption)
    {
        return false;
    }

    if (!IconScrollerView::PlaceAfter(
        IconOptionView(m_items[nItem].pOption),
        IconOptionView(pAnchorOption),
        kMaximumMainMenuOptionIndex
    ))
    {
        return false;
    }

    static constexpr std::size_t kLineCapacity = 160;
    char szLine[kLineCapacity]{};
    wsprintfA(
        szLine,
        "MainMenu item '%s' placed after icon %08X before finalization",
        m_items[nItem].snapshot.id.c_str(),
        static_cast<unsigned>(nAnchorHash)
    );
    NFSLog(szLine);
    return true;
}

bool CMainMenuFramework::ReplaceMainMenuVTable(native::IconScroller* pScreen)
{
    auto** const pCurrentVTable = *reinterpret_cast<void***>(pScreen);
    if (!GameMemory::IsReadable(pCurrentVTable, kScreenVirtualCount * sizeof(void*)))
    {
        return false;
    }
    for (std::size_t nSlot = 0u; nSlot < kScreenVirtualCount; ++nSlot)
    {
        if (!GameMemory::IsExecutableAddress(pCurrentVTable[nSlot]))
        {
            return false;
        }
        m_mainMenuVTable[nSlot] = pCurrentVTable[nSlot];
    }
    m_pPreviousNotify = reinterpret_cast<TScreenNotify>(m_mainMenuVTable[kNotifySlot]);
    m_pPreviousRefresh = reinterpret_cast<TScreenRefresh>(m_mainMenuVTable[kRefreshSlot]);
    m_mainMenuVTable[kNotifySlot] = reinterpret_cast<void*>(&NotifyMainMenu);
    m_mainMenuVTable[kRefreshSlot] = reinterpret_cast<void*>(&RefreshMainMenu);
    *reinterpret_cast<void***>(pScreen) = m_mainMenuVTable.data();

    auto* const pController = IconScrollerControllerView::CreateFromScreen(pScreen).GetNativeObject();
    auto** const pCurrentControllerVTable = *reinterpret_cast<void***>(pController);
    if (!GameMemory::IsReadable(pCurrentControllerVTable, kControllerVirtualCount * sizeof(void*)))
    {
        return false;
    }
    for (std::size_t nSlot = 0u; nSlot < kControllerVirtualCount; ++nSlot)
    {
        if (!GameMemory::IsExecutableAddress(pCurrentControllerVTable[nSlot]))
        {
            return false;
        }
        m_controllerVTable[nSlot] = pCurrentControllerVTable[nSlot];
    }
    m_pPreviousControllerTick = reinterpret_cast<TControllerTick>(m_controllerVTable[kControllerTickSlot]);
    m_controllerVTable[kControllerTickSlot] = reinterpret_cast<void*>(&TickMainMenuController);
    *reinterpret_cast<void***>(pController) = m_controllerVTable.data();
    return true;
}

native::IconScroller* CMainMenuFramework::OnCreateMainMenu(native::FEngScreenConstructorData* pConstructorData)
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
    SnapshotRegisteredItems();
    native::IconScroller* const pScreen = m_pPreviousFactory(pConstructorData);
    if (!GameMemory::IsReadable(pScreen, mw05::layout::UIMainSize))
    {
        NFSLogError("MainMenu framework: factory returned invalid screen");
        return pScreen;
    }
    m_pActiveMainMenuScreen = pScreen;
    if (m_nItemCount == 0u)
    {
        return pScreen;
    }
    bool bAnyItem = false;
    for (std::uint32_t nItem = 0u; nItem < m_nItemCount; ++nItem)
    {
        bAnyItem = bAnyItem || GameMemory::IsReadable(m_items[nItem].pOption, mw05::layout::IconOptionSize);
    }
    if (!bAnyItem)
    {
        NFSLogWarning("MainMenu framework: no registered item reached native finalization");
        return pScreen;
    }
    if (!ReplaceMainMenuVTable(pScreen))
    {
        NFSLogError("MainMenu framework: callback vtables could not be wrapped");
        return pScreen;
    }
    RefreshPresentations(pScreen);
    return pScreen;
}

void CMainMenuFramework::OnBuildMainMenuOptions(native::IconScroller* pScreen)
{
    if (!m_pPreviousBuildOptions)
    {
        return;
    }
    native::IconScroller* const pPreviousBuildingScreen = m_pBuildingMainMenuScreen;
    m_pBuildingMainMenuScreen = pScreen;
    m_pPreviousBuildOptions(pScreen);
    m_pBuildingMainMenuScreen = pPreviousBuildingScreen;
}

void CMainMenuFramework::OnBeforeMainMenuFinalize(native::IconScroller* pScreen, const char* szPackageName)
{
    if (!GameMemory::IsReadable(pScreen, mw05::layout::UIMainSize) || !GameMemory::IsReadable(
            szPackageName,
            sizeof(kMainMenuPackage)
        ) || lstrcmpiA(szPackageName, kMainMenuPackage) != 0)
    {
        return;
    }
    for (std::uint32_t nItem = 0u; nItem < m_nItemCount; ++nItem)
    {
        const std::uint32_t nOptionIndex = mw05::GetField<std::uint32_t>(
            pScreen,
            mw05::layout::IconScrollerNextOptionIndex
        );
        if (!PrepareActivePackageSlot(nOptionIndex) || !AddItem(pScreen, nItem, nOptionIndex))
        {
            static constexpr std::size_t kLineCapacity = 160;
            char szLine[kLineCapacity]{};
            wsprintfA(
                szLine,
                "MainMenu framework skipped item '%s' at option_%u",
                m_items[nItem].snapshot.id.c_str(),
                static_cast<unsigned>(nOptionIndex)
            );
            NFSLog(szLine);
            continue;
        }
        static constexpr std::size_t kLineCapacity = 160;
        char szLine[kLineCapacity]{};
        wsprintfA(
            szLine,
            "MainMenu framework inserted '%s' as option_%u before finalization",
            m_items[nItem].snapshot.id.c_str(),
            static_cast<unsigned>(nOptionIndex)
        );
        NFSLog(szLine);
    }
    m_pActiveMainMenuScreen = pScreen;
}

std::uint32_t CMainMenuFramework::OnReactCustomItem(
    native::IconOption* pOption,
    const char* szPackageName,
    std::uint32_t nMessage,
    void* pObject,
    std::uint32_t nParam1,
    std::uint32_t nParam2
)
{
    const TItemHandle nItem = FindOptionIndex(pOption);
    if (nItem != InvalidItem && nMessage == mw05::feng_message::ButtonPressed)
    {
        ActivateItem(nItem, pOption, szPackageName, nMessage, pObject, nParam1, nParam2);
    }
    return 0u;
}

void CMainMenuFramework::OnMainMenuNotify(
    native::IconScroller* pScreen,
    std::uint32_t nMessage,
    void* pObject,
    std::uint32_t nParam1,
    std::uint32_t nParam2
)
{
    if (g_pGame->pUI->pDialogs->HandleResponse(
            FrontendScreenView(reinterpret_cast<native::FrontendScreen*>(pScreen)).GetPackageName(),
            pScreen, nMessage)) return;

    native::IconOption* pCurrentOption = nullptr;
    if (GameMemory::IsReadable(pScreen, mw05::layout::IconScrollerCurrentOption + sizeof(void*)))
    {
        pCurrentOption = IconScrollerView(pScreen).GetCurrentOption().GetNativeObject();
    }
    const TItemHandle nSelectedItem = FindOptionIndex(pCurrentOption);
    const bool bAccept = nMessage == mw05::feng_message::PadAccept || nMessage == mw05::feng_message::ButtonPressed;
    auto disposition = InputDisposition::ContinueNative;
    if (bAccept && nSelectedItem != InvalidItem)
    {
        disposition = ActivateItem(
            nSelectedItem,
            pCurrentOption,
            FrontendScreenView(reinterpret_cast<native::FrontendScreen*>(pScreen)).GetPackageName(),
            nMessage,
            pObject,
            nParam1,
            nParam2
        );
    }
    DispatchNotifications(ENotifyPhase::BeforeNative, pScreen, nMessage, pObject, nParam1, nParam2, nSelectedItem);
    // A blocked action must not reach IconScrollerMenu::Notify: its native
    // BUTTON_PRESSED path disables input and starts the menu exit animation.
    if (disposition == InputDisposition::ContinueNative && m_pPreviousNotify)
    {
        m_pPreviousNotify(pScreen, nMessage, pObject, nParam1, nParam2);
    }
    RefreshPresentations(pScreen);
    DispatchNotifications(ENotifyPhase::AfterNative, pScreen, nMessage, pObject, nParam1, nParam2, nSelectedItem);
}

void CMainMenuFramework::OnMainMenuRefresh(native::IconScroller* pScreen)
{
    if (m_pPreviousRefresh)
    {
        m_pPreviousRefresh(pScreen);
    }
    RefreshPresentations(pScreen);
}

void CMainMenuFramework::OnMainMenuControllerTick(native::IconScrollerController* pController)
{
    if (m_pPreviousControllerTick)
    {
        m_pPreviousControllerTick(pController);
    }
    auto* const pScreen = IconScrollerControllerView(pController).GetScreen();
    if (pScreen == m_pActiveMainMenuScreen)
    {
        RefreshPresentations(pScreen);
    }
}

void CMainMenuFramework::RefreshPresentations(native::IconScroller* pScreen)
{
    using TSetTexture = void(NFSMOD_CDECL*)(void* pObject, std::uint32_t nTextureHash);
    using TGetTextureInfo = void*(NFSMOD_CDECL*)(
        std::uint32_t nTextureHash,
        int nReturnDefault,
        int nIncludeUnloadedTextures
    );
    using TSetText = int(NFSMOD_CDECL*)(const char* szPackageName, void* pText, const char* szFormat, ...);
    const auto pSetTexture = GameMemory::GetRebasedFunction<TSetTexture>(mw05::address::function::FEngSetObjectTexture);
    const auto pGetTextureInfo = GameMemory::GetRebasedFunction<TGetTextureInfo>(mw05::address::function::GetTextureInfo);
    const auto pSetText = GameMemory::GetRebasedFunction<TSetText>(mw05::address::function::FEngSetFormattedText);
    native::IconOption* pCurrentOption = nullptr;
    void* pText = nullptr;
    const char* szPackageName = nullptr;
    if (GameMemory::IsReadable(pScreen, mw05::layout::UIMainSize))
    {
        const auto screen = IconScrollerView(pScreen);
        pCurrentOption = screen.GetCurrentOption().GetNativeObject();
        pText = screen.GetPrimaryText().GetNativeObject();
        szPackageName = FrontendScreenView(reinterpret_cast<native::FrontendScreen*>(pScreen)).GetPackageName();
    }

    for (std::uint32_t nItem = 0u; nItem < m_nItemCount; ++nItem)
    {
        auto& item = m_items[nItem];
        if (!GameMemory::IsReadable(item.pOption, mw05::layout::IconOptionSize))
        {
            continue;
        }
        void* const pBoundObject = IconOptionView(item.pOption).GetBoundObject().GetNativeObject();
        if (GameMemory::IsReadable(pBoundObject, mw05::layout::FEObjectSize) && GameMemory::IsExecutableAddress(
                reinterpret_cast<const void*>(pSetTexture)
            ))
        {
            if (!item.bTextureResolved && item.nTextureResolvePolls != 0u && GameMemory::IsExecutableAddress(
                    reinterpret_cast<const void*>(pGetTextureInfo)
                ))
            {
                --item.nTextureResolvePolls;
                if (TextureInfoView::FindLoaded(item.snapshot.nIconHash).Matches(item.snapshot.nIconHash))
                {
                    item.bTextureResolved = true;
                    item.bTextureUnavailableLogged = false;
                    FEObjectView(static_cast<native::FEObject*>(pBoundObject)).SetTexture(0u);
                    FEObjectView(static_cast<native::FEObject*>(pBoundObject)).SetTexture(item.snapshot.nIconHash);
                }
                else if (item.nTextureResolvePolls == 0u && !item.bTextureUnavailableLogged)
                {
                    static constexpr std::size_t kLineCapacity = 160;
                    char szLine[kLineCapacity]{};
                    wsprintfA(
                        szLine,
                        "MainMenu texture for '%s' did not reach loaded TPK registry",
                        item.snapshot.id.c_str()
                    );
                    NFSLog(szLine);
                    item.bTextureUnavailableLogged = true;
                }
            }
            FEObjectView(static_cast<native::FEObject*>(pBoundObject)).SetTexture(item.snapshot.nIconHash);
        }

        if (pCurrentOption != item.pOption || (!item.snapshot.hasSelectedLabel && !item.snapshot.pSelectedLabel) || !
            GameMemory::IsReadable(pText, mw05::layout::FEObjectRenderState + sizeof(void*)) || !GameMemory::IsReadable(
                szPackageName,
                sizeof(kMainMenuPackage)
            ) || !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(pSetText)))
        {
            continue;
        }
        const char* label = item.snapshot.pSelectedLabel
                                ? item.snapshot.pSelectedLabel(item.snapshot.pContext)
                                : item.snapshot.selectedLabel.c_str();
        if (!label)
        {
            continue;
        }
        const std::string labelCopy(label);
        CFEText(static_cast<native::FEText*>(pText)).SetText(labelCopy.c_str());
        if (!item.bPresentationLogged)
        {
            static constexpr std::size_t kLineCapacity = 160;
            char szLine[kLineCapacity]{};
            wsprintfA(szLine, "MainMenu custom item '%s' selected with native presentation", item.snapshot.id.c_str());
            NFSLog(szLine);
            item.bPresentationLogged = true;
        }
    }
}

void CMainMenuFramework::DispatchNotifications(
    ENotifyPhase ePhase,
    native::IconScroller* pScreen,
    std::uint32_t nMessage,
    void* pObject,
    std::uint32_t nParam1,
    std::uint32_t nParam2,
    TItemHandle nSelectedItem
)
{
    for (std::uint32_t nItem = 0u; nItem < m_nItemCount; ++nItem)
    {
        const auto& descriptor = m_items[nItem].snapshot.GetDescriptor();
        if (!descriptor.pNotify)
        {
            continue;
        }
        SNotification notification{};
        notification.nItem = m_items[nItem].handle;
        notification.ePhase = ePhase;
        notification.pScreen = pScreen;
        notification.nMessage = nMessage;
        notification.pObject = pObject;
        notification.nParam1 = nParam1;
        notification.nParam2 = nParam2;
        notification.bCustomItemSelected = nSelectedItem != InvalidItem;
        notification.bThisItemSelected = nSelectedItem == nItem;
        descriptor.pNotify(descriptor.pContext, notification);
    }
}

CMainMenuFramework::InputDisposition CMainMenuFramework::ActivateItem(
    TItemHandle nItem,
    native::IconOption* pOption,
    const char* szPackageName,
    std::uint32_t nMessage,
    void* pObject,
    std::uint32_t nParam1,
    std::uint32_t nParam2
)
{
    if (nItem >= m_nItemCount || !m_items[nItem].snapshot.pActivate)
    {
        return InputDisposition::ContinueNative;
    }
    SAction action{};
    action.nItem = m_items[nItem].handle;
    action.pOption = pOption;
    action.szPackageName = szPackageName;
    action.nMessage = nMessage;
    action.pObject = pObject;
    action.nParam1 = nParam1;
    action.nParam2 = nParam2;
    const auto& descriptor = m_items[nItem].snapshot.GetDescriptor();
    return descriptor.pActivate(descriptor.pContext, action);
}

std::uint32_t CMainMenuFramework::FindOptionIndex(native::IconOption* pOption) const
{
    for (std::uint32_t nItem = 0u; nItem < m_nItemCount; ++nItem)
    {
        if (m_items[nItem].pOption == pOption && pOption)
        {
            return nItem;
        }
    }
    return InvalidItem;
}

void CMainMenuFramework::NFSLog(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

CMainMenuFramework* CMainMenuFramework::s_pInstance = nullptr;
} // namespace cpa::nfs
