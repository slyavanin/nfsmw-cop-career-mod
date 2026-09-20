#include "frontend/icon_scroller_menu_framework.hpp"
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
constexpr std::size_t kFactoryRecordSize = 8u;
constexpr std::size_t kFactoryNameOffset = 0u;
constexpr std::size_t kFactoryFunctionOffset = 4u;
constexpr std::size_t kScreenVirtualCount = game::slot::FrontendScreenVirtualCount;
constexpr std::size_t kNotifySlot = 1u;
constexpr std::size_t kRefreshSlot = 3u;
constexpr std::uint32_t kMaximumOptionTraversal = 32u;

bool BuildRelativeCall(
    std::uintptr_t nPreferredAddress,
    const void* pDestination,
    std::uint8_t (&call)[x86::RelativeBranchSize]
)
{
    auto* const pInstruction = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(nPreferredAddress));
    const std::intptr_t nDisplacement = reinterpret_cast<std::intptr_t>(pDestination) - reinterpret_cast<std::intptr_t>(
                                            pInstruction + x86::RelativeBranchSize);
    if (!pDestination || nDisplacement < INT32_MIN || nDisplacement > INT32_MAX)
    {
        return false;
    }
    call[0] = x86::CallRelative;
    const auto nRelative = static_cast<std::int32_t>(nDisplacement);
    std::memcpy(call + 1u, &nRelative, sizeof(nRelative));
    return true;
}
} // namespace

bool CIconScrollerMenuFramework::RegisterMenu(const SMenuDescriptor& descriptor)
{
    if (m_bInstalled || m_nMenuCount >= MaximumMenus || !descriptor.szId || descriptor.szId[0] == '\0' || !descriptor.
        szPackageName || descriptor.szPackageName[0] == '\0' || !descriptor.pIsActive || !descriptor.pItems ||
        descriptor.nItemCount == 0u || descriptor.nItemCount > MaximumItems)
    {
        return false;
    }
    for (std::uint32_t nMenu = 0u; nMenu < m_nMenuCount; ++nMenu)
    {
        if (lstrcmpiA(m_menus[nMenu].descriptor.szId, descriptor.szId) == 0 || lstrcmpiA(
                m_menus[nMenu].descriptor.szPackageName,
                descriptor.szPackageName
            ) != 0)
        {
            return false;
        }
    }
    for (std::uint32_t nItem = 0u; nItem < descriptor.nItemCount; ++nItem)
    {
        const auto& item = descriptor.pItems[nItem];
        if (!item.szId || item.szId[0] == '\0' || item.nStockIconHash == 0u)
        {
            return false;
        }
        for (std::uint32_t nPrevious = 0u; nPrevious < nItem; ++nPrevious)
        {
            if (item.nStockIconHash == descriptor.pItems[nPrevious].nStockIconHash || lstrcmpiA(
                    item.szId,
                    descriptor.pItems[nPrevious].szId
                ) == 0)
            {
                return false;
            }
        }
    }

    auto& registered = m_menus[m_nMenuCount++];
    registered.descriptor = descriptor;
    for (std::uint32_t nItem = 0u; nItem < descriptor.nItemCount; ++nItem)
    {
        registered.items[nItem] = descriptor.pItems[nItem];
    }
    registered.descriptor.pItems = registered.items.data();
    return true;
}

bool CIconScrollerMenuFramework::Install(TLog pLog)
{
    if (m_bInstalled)
    {
        return s_pInstance == this;
    }
    if (m_nMenuCount == 0u || s_pInstance)
    {
        return false;
    }
    m_pLog = pLog;
    const char* const szPackageName = m_menus[0].descriptor.szPackageName;
    auto* const pBegin = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::global::FEngScreenFactoryTableBegin
    ));
    auto* const pEnd = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::global::FEngScreenFactoryTableEnd
    ));
    if (!GameMemory::IsReadable(pBegin, static_cast<std::size_t>(pEnd - pBegin)))
    {
        Log("IconScroller menu framework unavailable: factory table unreadable");
        return false;
    }

    TScreenFactory* pFactoryField = nullptr;
    for (auto* pRecord = pBegin; pRecord < pEnd; pRecord += kFactoryRecordSize)
    {
        const auto* const szRecordName = *reinterpret_cast<const char* const*>(pRecord + kFactoryNameOffset);
        if (GameMemory::IsReadable(szRecordName, 1u) && lstrcmpiA(szRecordName, szPackageName) == 0)
        {
            pFactoryField = reinterpret_cast<TScreenFactory*>(pRecord + kFactoryFunctionOffset);
            break;
        }
    }
    if (!pFactoryField || !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(*pFactoryField)))
    {
        Log("IconScroller menu framework unavailable: package factory missing");
        return false;
    }

    m_pPreviousFactory = *pFactoryField;
    m_pAddOption = GameMemory::RebasedFunction<TAddOption>(game::address::function::IconScrollerAddOption);
    std::uint8_t replacementNewCall[x86::RelativeBranchSize]{};
    std::uint8_t replacementRapSheetCall[x86::RelativeBranchSize]{};
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(m_pAddOption)) || !BuildRelativeCall(
            game::address::callsite::CareerNewAddOption,
            reinterpret_cast<const void*>(&AddCareerNewOption),
            replacementNewCall
        ) || !BuildRelativeCall(
            game::address::callsite::CareerRapSheetAddOption,
            reinterpret_cast<const void*>(&AddCareerNewOption),
            replacementRapSheetCall
        ))
    {
        m_pPreviousFactory = nullptr;
        m_pAddOption = nullptr;
        Log("IconScroller menu framework unavailable: native AddOption missing");
        return false;
    }
    s_pInstance = this;
    if (!CodePatcher::Patch(
        game::address::callsite::CareerNewAddOption,
        profile::kExpectedCareerNewAddOptionCall,
        replacementNewCall,
        sizeof(replacementNewCall),
        false
    ))
    {
        s_pInstance = nullptr;
        m_pPreviousFactory = nullptr;
        m_pAddOption = nullptr;
        Log("IconScroller menu framework unavailable: Career AddOption call changed");
        return false;
    }
    if (!CodePatcher::Patch(
        game::address::callsite::CareerRapSheetAddOption,
        profile::kExpectedCareerRapSheetAddOptionCall,
        replacementRapSheetCall,
        sizeof(replacementRapSheetCall),
        false
    ))
    {
        CodePatcher::Patch(
            game::address::callsite::CareerNewAddOption,
            profile::kExpectedCareerNewAddOptionCall,
            replacementNewCall,
            sizeof(replacementNewCall),
            true
        );
        s_pInstance = nullptr;
        m_pPreviousFactory = nullptr;
        m_pAddOption = nullptr;
        Log("IconScroller menu framework unavailable: Career Rap Sheet AddOption call changed");
        return false;
    }
    DWORD nOldProtection = 0u;
    if (!VirtualProtect(pFactoryField, sizeof(*pFactoryField), PAGE_READWRITE, &nOldProtection))
    {
        CodePatcher::Patch(
            game::address::callsite::CareerNewAddOption,
            profile::kExpectedCareerNewAddOptionCall,
            replacementNewCall,
            sizeof(replacementNewCall),
            true
        );
        CodePatcher::Patch(
            game::address::callsite::CareerRapSheetAddOption,
            profile::kExpectedCareerRapSheetAddOptionCall,
            replacementRapSheetCall,
            sizeof(replacementRapSheetCall),
            true
        );
        s_pInstance = nullptr;
        m_pPreviousFactory = nullptr;
        m_pAddOption = nullptr;
        Log("IconScroller menu framework unavailable: factory field protected");
        return false;
    }
    *pFactoryField = &CreateScreen;
    DWORD nIgnoredProtection = 0u;
    VirtualProtect(pFactoryField, sizeof(*pFactoryField), nOldProtection, &nIgnoredProtection);
    FlushInstructionCache(GetCurrentProcess(), pFactoryField, sizeof(*pFactoryField));
    m_bInstalled = true;

    static constexpr std::size_t kLineCapacity = 160;
    char szLine[kLineCapacity]{};
    wsprintfA(
        szLine,
        "IconScroller menu framework installed for %s with %u variant(s)",
        szPackageName,
        static_cast<unsigned>(m_nMenuCount)
    );
    Log(szLine);
    return true;
}

void* CPA_CDECL CIconScrollerMenuFramework::CreateScreen(void* pConstructorData)
{
    return s_pInstance ? s_pInstance->OnCreateScreen(pConstructorData) : nullptr;
}

std::uint32_t CPA_FASTCALL CIconScrollerMenuFramework::ReactItem(
    void* pOption,
    void*,
    const char* szPackageName,
    std::uint32_t nMessage,
    void* pObject,
    std::uint32_t nParam1,
    std::uint32_t nParam2
)
{
    return s_pInstance ? s_pInstance->OnReactItem(pOption, szPackageName, nMessage, pObject, nParam1, nParam2) : 0u;
}

void CPA_FASTCALL CIconScrollerMenuFramework::NotifyScreen(
    void* pScreen,
    void*,
    std::uint32_t nMessage,
    void* pObject,
    std::uint32_t nParam1,
    std::uint32_t nParam2
)
{
    if (s_pInstance)
    {
        s_pInstance->OnNotifyScreen(pScreen, nMessage, pObject, nParam1, nParam2);
    }
}

void CPA_FASTCALL CIconScrollerMenuFramework::RefreshScreen(void* pScreen, void*)
{
    if (s_pInstance)
    {
        s_pInstance->OnRefreshScreen(pScreen);
    }
}

void* CPA_FASTCALL CIconScrollerMenuFramework::AddCareerNewOption(void* pScreen, void*, void* pOption)
{
    return s_pInstance ? s_pInstance->OnAddCareerNewOption(pScreen, pOption) : nullptr;
}

void* CIconScrollerMenuFramework::OnCreateScreen(void* pConstructorData)
{
    if (!m_pPreviousFactory)
    {
        return nullptr;
    }
    void* const pScreen = m_pPreviousFactory(pConstructorData);
    if (!GameMemory::IsReadable(pScreen, game::layout::IconScrollerDeferredParam2 + sizeof(std::uint32_t)))
    {
        return pScreen;
    }

    SRegisteredMenu* pSelectedMenu = nullptr;
    for (std::uint32_t nMenu = 0u; nMenu < m_nMenuCount; ++nMenu)
    {
        auto& menu = m_menus[nMenu];
        if (menu.descriptor.pIsActive(menu.descriptor.pContext))
        {
            pSelectedMenu = &menu;
            break;
        }
    }
    if (!pSelectedMenu)
    {
        m_pActiveMenu = nullptr;
        m_pActiveScreen = nullptr;
        m_nActiveItemCount = 0u;
        return pScreen;
    }
    if (!ApplyMenu(pScreen, *pSelectedMenu))
    {
        Log("IconScroller menu framework left the native screen unchanged");
        return pScreen;
    }
    return pScreen;
}

std::uint32_t CIconScrollerMenuFramework::OnReactItem(
    void* pOption,
    const char* szPackageName,
    std::uint32_t nMessage,
    void* pObject,
    std::uint32_t nParam1,
    std::uint32_t nParam2
)
{
    auto* const pItem = FindActiveItem(pOption);
    if (!pItem || !pItem->pPreviousReact)
    {
        return 0u;
    }
    const std::uint32_t nItem = FindActiveItemIndex(pOption);
    bool bConsumed = false;
    if (!m_bActivationDispatched && nMessage == game::feng_message::ButtonPressed && pItem->pDescriptor->pActivate)
    {
        SAction action{};
        action.nItem = nItem;
        action.pOption = pOption;
        action.szPackageName = szPackageName;
        action.nMessage = nMessage;
        action.pObject = pObject;
        action.nParam1 = nParam1;
        action.nParam2 = nParam2;
        bConsumed = pItem->pDescriptor->pActivate(pItem->pDescriptor->pContext, action);
    }
    return bConsumed ? 0u : pItem->pPreviousReact(pOption, szPackageName, nMessage, pObject, nParam1, nParam2);
}

void CIconScrollerMenuFramework::OnNotifyScreen(
    void* pScreen,
    std::uint32_t nMessage,
    void* pObject,
    std::uint32_t nParam1,
    std::uint32_t nParam2
)
{
    if (m_pActiveMenu && m_pActiveMenu->descriptor.pNotify)
    {
        m_pActiveMenu->descriptor.pNotify(m_pActiveMenu->descriptor.pContext, nMessage, pObject, nParam1, nParam2);
    }
    // IconScroller::Notify starts the exit animation before the option's
    // React callback can consume the press. Decide at the screen boundary.
    bool consumed = false;
    bool dispatched = false;
    if (pScreen == m_pActiveScreen && nMessage == game::feng_message::ButtonPressed && GameMemory::IsReadable(
            pScreen,
            game::layout::IconScrollerAcceptEnabled + 1u
        ) && game::Field<std::uint8_t>(pScreen, game::layout::IconScrollerAcceptEnabled))
    {
        void* option = game::Field<void*>(pScreen, game::layout::IconScrollerCurrentOption);
        auto* item = FindActiveItem(option);
        if (item && item->pDescriptor->pActivate && GameMemory::IsReadable(option, game::layout::IconOptionSize) && !
            game::Field<std::uint8_t>(option, game::layout::IconOptionInputBlocked) && !game::Field<std::uint8_t>(
                option,
                game::layout::IconOptionLocked
            ) && game::Field<void*>(option, game::layout::IconOptionBoundObject) == pObject)
        {
            SAction action{};
            action.nItem = FindActiveItemIndex(option);
            action.pOption = option;
            action.szPackageName = game::Field<const char*>(pScreen, game::layout::FrontendScreenPackageName);
            action.nMessage = nMessage;
            action.pObject = pObject;
            action.nParam1 = nParam1;
            action.nParam2 = nParam2;
            consumed = item->pDescriptor->pActivate(item->pDescriptor->pContext, action);
            dispatched = true;
        }
    }
    const bool previousDispatch = m_bActivationDispatched;
    m_bActivationDispatched = previousDispatch || dispatched;
    if (!consumed && m_pPreviousNotify)
    {
        m_pPreviousNotify(pScreen, nMessage, pObject, nParam1, nParam2);
    }
    m_bActivationDispatched = previousDispatch;
    RefreshPresentation(pScreen);
}

void CIconScrollerMenuFramework::OnRefreshScreen(void* pScreen)
{
    if (m_pPreviousRefresh)
    {
        m_pPreviousRefresh(pScreen);
    }
    RefreshPresentation(pScreen);
}

void* CIconScrollerMenuFramework::OnAddCareerNewOption(void* pScreen, void* pOption)
{
    if (!m_pAddOption)
    {
        return nullptr;
    }
    if (!ShouldSuppressOption(pOption))
    {
        return m_pAddOption(pScreen, pOption);
    }

    using TDeletingDestructor = void(CPA_THISCALL*)(void* pObject, std::uint32_t nFlags);
    if (!GameMemory::IsReadable(pOption, game::layout::IconOptionSize))
    {
        return m_pAddOption(pScreen, pOption);
    }
    auto** const pVTable = *reinterpret_cast<void***>(pOption);
    if (!GameMemory::IsReadable(pVTable, sizeof(void*)) || !GameMemory::IsExecutableAddress(pVTable[0]))
    {
        return m_pAddOption(pScreen, pOption);
    }
    reinterpret_cast<TDeletingDestructor>(pVTable[0])(pOption, 1u);
    Log("IconScroller suppressed a stock item before native carousel finalization");
    return nullptr;
}

bool CIconScrollerMenuFramework::ShouldSuppressOption(void* pOption) const
{
    if (!GameMemory::IsReadable(pOption, game::layout::IconOptionSize))
    {
        return false;
    }
    const std::uint32_t nIconHash = game::Field<const std::uint32_t>(pOption, game::layout::IconOptionIconHash);
    for (std::uint32_t nMenu = 0u; nMenu < m_nMenuCount; ++nMenu)
    {
        const auto& menu = m_menus[nMenu];
        if (!menu.descriptor.pIsActive(menu.descriptor.pContext))
        {
            continue;
        }
        for (std::uint32_t nItem = 0u; nItem < menu.descriptor.nItemCount; ++nItem)
        {
            const auto& item = menu.items[nItem];
            if (item.bSuppress && item.nStockIconHash == nIconHash)
            {
                return true;
            }
        }
    }
    return false;
}

bool CIconScrollerMenuFramework::ApplyMenu(void* pScreen, SRegisteredMenu& menu)
{
    using TSetTexture = void(CPA_CDECL*)(void* pObject, std::uint32_t nTextureHash);
    const auto pSetTexture = GameMemory::RebasedFunction<TSetTexture>(game::address::function::FEngSetObjectTexture);

    m_pActiveMenu = &menu;
    m_pActiveScreen = pScreen;
    m_nActiveItemCount = 0u;
    for (auto& item : m_activeItems)
    {
        item = {};
    }

    for (std::uint32_t nItem = 0u; nItem < menu.descriptor.nItemCount; ++nItem)
    {
        const auto& descriptor = menu.items[nItem];
        if (descriptor.bSuppress)
        {
            continue;
        }
        void* const pOption = FindOptionByIconHash(pScreen, descriptor.nStockIconHash);
        if (!GameMemory::IsReadable(pOption, game::layout::IconOptionSize))
        {
            static constexpr std::size_t kLineCapacity = 160;
            char szLine[kLineCapacity]{};
            wsprintfA(
                szLine,
                "IconScroller variant '%s' could not match item '%s' (%08X)",
                menu.descriptor.szId,
                descriptor.szId,
                static_cast<unsigned>(descriptor.nStockIconHash)
            );
            Log(szLine);
            continue;
        }
        auto** const pVTable = *reinterpret_cast<void***>(pOption);
        if (!GameMemory::IsReadable(pVTable, game::slot::IconOptionVirtualCount * sizeof(void*)) || !
            GameMemory::IsExecutableAddress(pVTable[0]) || !GameMemory::IsExecutableAddress(pVTable[1]))
        {
            continue;
        }

        auto& active = m_activeItems[m_nActiveItemCount];
        active.pDescriptor = &descriptor;
        active.pOption = pOption;
        active.pPreviousReact = reinterpret_cast<TItemReact>(pVTable[1]);
        m_itemVTables[m_nActiveItemCount][0] = pVTable[0];
        m_itemVTables[m_nActiveItemCount][1] = reinterpret_cast<void*>(&ReactItem);
        *reinterpret_cast<void***>(pOption) = m_itemVTables[m_nActiveItemCount].data();
        ++m_nActiveItemCount;

        if (descriptor.nIconHash != 0u)
        {
            game::Field<std::uint32_t>(pOption, game::layout::IconOptionIconHash) = descriptor.nIconHash;
            void* const pObject = game::Field<void*>(pOption, game::layout::IconOptionBoundObject);
            if (GameMemory::IsReadable(pObject, game::layout::FEObjectSize) && GameMemory::IsExecutableAddress(
                    reinterpret_cast<const void*>(pSetTexture)
                ))
            {
                pSetTexture(pObject, descriptor.nIconHash);
            }
        }
        if (descriptor.nLanguageHash != 0u)
        {
            game::Field<std::uint32_t>(pOption, game::layout::IconOptionLabelHash) = descriptor.nLanguageHash;
        }
        if (descriptor.nAuxiliaryHash != 0u)
        {
            game::Field<std::uint32_t>(pOption, game::layout::IconOptionAuxiliaryHash) = descriptor.nAuxiliaryHash;
        }
    }

    if (m_nActiveItemCount == 0u || !ReplaceScreenVTable(pScreen))
    {
        m_pActiveMenu = nullptr;
        m_pActiveScreen = nullptr;
        m_nActiveItemCount = 0u;
        return false;
    }
    RefreshPresentation(pScreen);
    static constexpr std::size_t kLineCapacity = 160;
    char szLine[kLineCapacity]{};
    wsprintfA(
        szLine,
        "IconScroller variant '%s' applied with %u native item(s)",
        menu.descriptor.szId,
        static_cast<unsigned>(m_nActiveItemCount)
    );
    Log(szLine);
    return true;
}

bool CIconScrollerMenuFramework::ReplaceScreenVTable(void* pScreen)
{
    auto** const pVTable = *reinterpret_cast<void***>(pScreen);
    if (!GameMemory::IsReadable(pVTable, kScreenVirtualCount * sizeof(void*)))
    {
        return false;
    }
    for (std::size_t nSlot = 0u; nSlot < kScreenVirtualCount; ++nSlot)
    {
        if (!GameMemory::IsExecutableAddress(pVTable[nSlot]))
        {
            return false;
        }
        m_screenVTable[nSlot] = pVTable[nSlot];
    }
    m_pPreviousNotify = reinterpret_cast<TScreenNotify>(m_screenVTable[kNotifySlot]);
    m_pPreviousRefresh = reinterpret_cast<TScreenRefresh>(m_screenVTable[kRefreshSlot]);
    m_screenVTable[kNotifySlot] = reinterpret_cast<void*>(&NotifyScreen);
    m_screenVTable[kRefreshSlot] = reinterpret_cast<void*>(&RefreshScreen);
    *reinterpret_cast<void***>(pScreen) = m_screenVTable.data();
    return true;
}

void CIconScrollerMenuFramework::RefreshPresentation(void* pScreen)
{
    if (pScreen != m_pActiveScreen || !m_pActiveMenu)
    {
        return;
    }
    using TSetText = int(CPA_CDECL*)(const char* szPackageName, void* pText, const char* szFormat, ...);
    using TSetNamedText = int(CPA_CDECL*)(
        const char* szPackageName,
        std::uint32_t nObjectHash,
        const char* szFormat,
        ...
    );
    const auto pSetText = GameMemory::RebasedFunction<TSetText>(game::address::function::FEngSetFormattedText);
    const auto pSetNamedText = GameMemory::RebasedFunction<TSetNamedText>(
        game::address::function::FEngSetNamedFormattedText
    );
    const char* const szPackageName = game::Field<const char*>(pScreen, game::layout::FrontendScreenPackageName);
    void* const pCurrentOption = game::Field<void*>(pScreen, game::layout::IconScrollerCurrentOption);
    const std::uint32_t nSelectedItem = FindActiveItemIndex(pCurrentOption);

    if (nSelectedItem != InvalidItem && m_activeItems[nSelectedItem].pDescriptor->szSelectedLabel &&
        GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(pSetText)))
    {
        void* const pText = game::Field<void*>(pScreen, game::layout::IconScrollerPrimaryText);
        if (GameMemory::IsReadable(pText, game::layout::FEObjectRenderState + sizeof(void*)))
        {
            pSetText(szPackageName, pText, "%s", m_activeItems[nSelectedItem].pDescriptor->szSelectedLabel);
        }
    }

    const auto& descriptor = m_pActiveMenu->descriptor;
    if (descriptor.szTitle && GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(pSetNamedText)))
    {
        if (descriptor.nTitleObjectHash1 != 0u)
        {
            pSetNamedText(szPackageName, descriptor.nTitleObjectHash1, "%s", descriptor.szTitle);
        }
        if (descriptor.nTitleObjectHash2 != 0u)
        {
            pSetNamedText(szPackageName, descriptor.nTitleObjectHash2, "%s", descriptor.szTitle);
        }
    }
    if (descriptor.pPresent)
    {
        SPresentation presentation{};
        presentation.pScreen = pScreen;
        presentation.szPackageName = szPackageName;
        presentation.nSelectedItem = nSelectedItem;
        descriptor.pPresent(descriptor.pContext, presentation);
    }
}

void* CIconScrollerMenuFramework::FindOptionByIconHash(void* pScreen, std::uint32_t nIconHash) const
{
    void* const pCurrent = game::Field<void*>(pScreen, game::layout::IconScrollerCurrentOption);
    if (!GameMemory::IsReadable(pCurrent, game::layout::IconOptionSize))
    {
        return nullptr;
    }
    if (game::Field<std::uint32_t>(pCurrent, game::layout::IconOptionIconHash) == nIconHash)
    {
        return pCurrent;
    }

    auto* const pCurrentLink = static_cast<std::uint8_t*>(pCurrent) + game::layout::IconOptionNextLink;
    for (std::size_t nDirection = 0u; nDirection < game::layout::IntrusiveListDirectionCount; ++nDirection)
    {
        void* pLink = pCurrentLink;
        for (std::uint32_t nProbe = 0u; nProbe < kMaximumOptionTraversal; ++nProbe)
        {
            if (!GameMemory::IsReadable(pLink, game::layout::IntrusiveListLinkSize))
            {
                break;
            }
            pLink = game::Field<void*>(pLink, nDirection * sizeof(void*));
            if (pLink == pCurrentLink)
            {
                break;
            }
            if (!GameMemory::IsReadable(pLink, game::layout::IntrusiveListLinkSize))
            {
                break;
            }
            auto* const pCandidate = static_cast<std::uint8_t*>(pLink) - game::layout::IconOptionNextLink;
            if (GameMemory::IsReadable(pCandidate, game::layout::IconOptionSize) && game::Field<std::uint32_t>(
                    pCandidate,
                    game::layout::IconOptionIconHash
                ) == nIconHash)
            {
                return pCandidate;
            }
        }
    }
    return nullptr;
}

CIconScrollerMenuFramework::SActiveItem* CIconScrollerMenuFramework::FindActiveItem(void* pOption)
{
    for (std::uint32_t nItem = 0u; nItem < m_nActiveItemCount; ++nItem)
    {
        if (m_activeItems[nItem].pOption == pOption)
        {
            return &m_activeItems[nItem];
        }
    }
    return nullptr;
}

std::uint32_t CIconScrollerMenuFramework::FindActiveItemIndex(void* pOption) const
{
    for (std::uint32_t nItem = 0u; nItem < m_nActiveItemCount; ++nItem)
    {
        if (m_activeItems[nItem].pOption == pOption)
        {
            return nItem;
        }
    }
    return InvalidItem;
}

void CIconScrollerMenuFramework::Log(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

CIconScrollerMenuFramework* CIconScrollerMenuFramework::s_pInstance = nullptr;
} // namespace cpa::nfs
