#pragma once

#include "platform/mw05/virtual_slots.hpp"

#include <array>
#include <cstdint>

#include "platform/calling_conventions.hpp"

namespace cpa::nfs
{
// Declarative variants for an existing native IconScrollerMenu package. The
// stock factory still allocates the screen, creates its options and finalizes
// the carousel. A matching variant only changes the resulting model and
// delegates animation, navigation, mouse binding and destruction to speed.exe.
class CIconScrollerMenuFramework final
{
public:
    static constexpr std::uint32_t MaximumMenus = 8u;
    static constexpr std::uint32_t MaximumItems = 8u;
    static constexpr std::uint32_t InvalidItem = 0xFFFFFFFFu;

    using TLog = void (*)(const char* szMessage);
    using TIsActive = bool (*)(void* pContext);

    struct SAction
    {
        std::uint32_t nItem = InvalidItem;
        void* pOption = nullptr;
        const char* szPackageName = nullptr;
        std::uint32_t nMessage = 0u;
        void* pObject = nullptr;
        std::uint32_t nParam1 = 0u;
        std::uint32_t nParam2 = 0u;
    };

    // Return true to consume BUTTON_PRESSED. Returning false delegates to the
    // stock React method retained from the option matched by nStockIconHash.
    using TActivate = bool (*)(void* pContext, const SAction& action);

    struct SPresentation
    {
        void* pScreen = nullptr;
        const char* szPackageName = nullptr;
        std::uint32_t nSelectedItem = InvalidItem;
    };

    using TPresent = void (*)(void* pContext, const SPresentation& presentation);
    using TNotify = void (*)(
        void* pContext,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );

    struct SItemDescriptor
    {
        const char* szId = nullptr;
        // Identifies an option created by the stock package factory.
        std::uint32_t nStockIconHash = 0u;
        // Zero retains the stock value.
        std::uint32_t nIconHash = 0u;
        std::uint32_t nLanguageHash = 0u;
        std::uint32_t nAuxiliaryHash = 0u;
        // Optional direct string used while this option is selected.
        const char* szSelectedLabel = nullptr;
        void* pContext = nullptr;
        TActivate pActivate = nullptr;
        // Omits this stock option while the native package factory is still
        // constructing the carousel. The game then finalizes, positions and
        // animates the remaining options through its ordinary code path.
        bool bSuppress = false;
    };

    struct SMenuDescriptor
    {
        const char* szId = nullptr;
        const char* szPackageName = nullptr;
        void* pContext = nullptr;
        TIsActive pIsActive = nullptr;
        TPresent pPresent = nullptr;
        TNotify pNotify = nullptr;
        // Optional direct title. Both hashes are supported because stock FNGs
        // commonly keep a visible title and a transition/title duplicate.
        const char* szTitle = nullptr;
        std::uint32_t nTitleObjectHash1 = 0u;
        std::uint32_t nTitleObjectHash2 = 0u;
        const SItemDescriptor* pItems = nullptr;
        std::uint32_t nItemCount = 0u;
    };

    bool RegisterMenu(const SMenuDescriptor& descriptor);
    bool Install(TLog pLog);

    bool IsInstalled() const
    {
        return m_bInstalled;
    }

    std::uint32_t MenuCount() const
    {
        return m_nMenuCount;
    }

    void* ActiveScreen() const
    {
        return m_pActiveScreen;
    }

private:
    using TScreenFactory = void*(CPA_CDECL*)(void* pConstructorData);
    using TScreenNotify = void(CPA_THISCALL*)(
        void* pScreen,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    using TScreenRefresh = void(CPA_THISCALL*)(void* pScreen);
    using TItemReact = std::uint32_t(CPA_THISCALL*)(
        void* pOption,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    using TAddOption = void*(CPA_THISCALL*)(void* pScreen, void* pOption);

    struct SRegisteredMenu
    {
        SMenuDescriptor descriptor{};
        std::array<SItemDescriptor, MaximumItems> items{};
    };

    struct SActiveItem
    {
        const SItemDescriptor* pDescriptor = nullptr;
        void* pOption = nullptr;
        TItemReact pPreviousReact = nullptr;
    };

    static void* CPA_CDECL CreateScreen(void* pConstructorData);
    static std::uint32_t CPA_FASTCALL ReactItem(
        void* pOption,
        void* pEdx,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    static void CPA_FASTCALL NotifyScreen(
        void* pScreen,
        void* pEdx,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    static void CPA_FASTCALL RefreshScreen(void* pScreen, void* pEdx);
    static void* CPA_FASTCALL AddCareerNewOption(void* pScreen, void* pEdx, void* pOption);

    void* OnCreateScreen(void* pConstructorData);
    std::uint32_t OnReactItem(
        void* pOption,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    void OnNotifyScreen(
        void* pScreen,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    void OnRefreshScreen(void* pScreen);
    void* OnAddCareerNewOption(void* pScreen, void* pOption);
    bool ShouldSuppressOption(void* pOption) const;
    bool ApplyMenu(void* pScreen, SRegisteredMenu& menu);
    bool ReplaceScreenVTable(void* pScreen);
    void RefreshPresentation(void* pScreen);
    void* FindOptionByIconHash(void* pScreen, std::uint32_t nIconHash) const;
    SActiveItem* FindActiveItem(void* pOption);
    std::uint32_t FindActiveItemIndex(void* pOption) const;
    void Log(const char* szMessage) const;

    static CIconScrollerMenuFramework* s_pInstance;

    TLog m_pLog = nullptr;
    TScreenFactory m_pPreviousFactory = nullptr;
    TScreenNotify m_pPreviousNotify = nullptr;
    TScreenRefresh m_pPreviousRefresh = nullptr;
    TAddOption m_pAddOption = nullptr;
    SRegisteredMenu* m_pActiveMenu = nullptr;
    void* m_pActiveScreen = nullptr;
    std::array<SRegisteredMenu, MaximumMenus> m_menus{};
    std::array<SActiveItem, MaximumItems> m_activeItems{};
    std::array<std::array<void*, game::slot::IconOptionVirtualCount>, MaximumItems> m_itemVTables{};
    std::array<void*, game::slot::FrontendScreenVirtualCount> m_screenVTable{};
    std::uint32_t m_nMenuCount = 0u;
    std::uint32_t m_nActiveItemCount = 0u;
    bool m_bInstalled = false;
    bool m_bActivationDispatched = false;
};
} // namespace cpa::nfs
