#pragma once
#include <NFSMODSDK/Game.MW05/Frontend/FEngScreenMetadata.h>
#include "platform/logger.hpp"
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/VirtualSlots.h>

#include <array>
#include <cstdint>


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
        native::IconOption* pOption = nullptr;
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
        native::IconScroller* pScreen = nullptr;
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

    std::uint32_t GetMenuCount() const
    {
        return m_nMenuCount;
    }

    void* GetActiveScreen() const
    {
        return m_pActiveScreen;
    }

private:
    using TScreenFactory = native::IconScroller*(NFSMOD_CDECL*)(mw05::FEngScreenConstructorData* pConstructorData);
    using TScreenNotify = void(NFSMOD_THISCALL*)(
        native::IconScroller* pScreen,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    using TScreenRefresh = void(NFSMOD_THISCALL*)(native::IconScroller* pScreen);
    using TItemReact = std::uint32_t(NFSMOD_THISCALL*)(
        native::IconOption* pOption,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    using TAddOption = void*(NFSMOD_THISCALL*)(native::IconScroller* pScreen, native::IconOption* pOption);

    struct SRegisteredMenu
    {
        SMenuDescriptor descriptor{};
        std::array<SItemDescriptor, MaximumItems> items{};
    };

    struct SActiveItem
    {
        const SItemDescriptor* pDescriptor = nullptr;
        native::IconOption* pOption = nullptr;
        TItemReact pPreviousReact = nullptr;
    };

    static native::IconScroller* NFSMOD_CDECL CreateScreen(mw05::FEngScreenConstructorData* pConstructorData);
    static std::uint32_t NFSMOD_FASTCALL ReactItem(
        native::IconOption* pOption,
        void* pEdx,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    static void NFSMOD_FASTCALL NotifyScreen(
        native::IconScroller* pScreen,
        void* pEdx,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    static void NFSMOD_FASTCALL RefreshScreen(native::IconScroller* pScreen, void* pEdx);
    static void* NFSMOD_FASTCALL AddCareerNewOption(
        native::IconScroller* pScreen,
        void* pEdx,
        native::IconOption* pOption
    );

    native::IconScroller* OnCreateScreen(mw05::FEngScreenConstructorData* pConstructorData);
    std::uint32_t OnReactItem(
        native::IconOption* pOption,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    void OnNotifyScreen(
        native::IconScroller* pScreen,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    void OnRefreshScreen(native::IconScroller* pScreen);
    void* OnAddCareerNewOption(native::IconScroller* pScreen, native::IconOption* pOption);
    bool ShouldSuppressOption(native::IconOption* pOption) const;
    bool ApplyMenu(native::IconScroller* pScreen, SRegisteredMenu& menu);
    bool ReplaceScreenVTable(native::IconScroller* pScreen);
    void RefreshPresentation(native::IconScroller* pScreen);
    native::IconOption* FindOptionByIconHash(native::IconScroller* pScreen, std::uint32_t nIconHash) const;
    SActiveItem* FindActiveItem(native::IconOption* pOption);
    std::uint32_t FindActiveItemIndex(native::IconOption* pOption) const;
    void NFSLog(const char* szMessage) const;

    static CIconScrollerMenuFramework* s_pInstance;

    TLog m_pLog = nullptr;
    TScreenFactory m_pPreviousFactory = nullptr;
    TScreenNotify m_pPreviousNotify = nullptr;
    TScreenRefresh m_pPreviousRefresh = nullptr;
    TAddOption m_pAddOption = nullptr;
    SRegisteredMenu* m_pActiveMenu = nullptr;
    native::IconScroller* m_pActiveScreen = nullptr;
    std::array<SRegisteredMenu, MaximumMenus> m_menus{};
    std::array<SActiveItem, MaximumItems> m_activeItems{};
    std::array<std::array<void*, mw05::slot::IconOptionVirtualCount>, MaximumItems> m_itemVTables{};
    std::array<void*, mw05::slot::FrontendScreenVirtualCount> m_screenVTable{};
    std::uint32_t m_nMenuCount = 0u;
    std::uint32_t m_nActiveItemCount = 0u;
    bool m_bInstalled = false;
    bool m_bActivationDispatched = false;
};
} // namespace cpa::nfs
