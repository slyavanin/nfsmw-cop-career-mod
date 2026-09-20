#pragma once

#include "platform/mw05/virtual_slots.hpp"

#include <array>
#include <cstdint>

#include "platform/calling_conventions.hpp"

namespace cpa::nfs
{
// Extends MainMenu.fng without implementing a second carousel. Registered
// items are inserted before speed.exe finalizes its native IconScroller, so
// the game remains the sole owner of links, distance styles and animation.
class CMainMenuFramework final
{
public:
    static constexpr std::uint32_t MaximumItems = 16u;
    static constexpr std::uint32_t InvalidItem = 0xFFFFFFFFu;
    using TLog = void (*)(const char* szMessage);
    using TEnsureResources = bool (*)();
    using TItemHandle = std::uint32_t;

    struct SAction
    {
        TItemHandle nItem = InvalidItem;
        void* pOption = nullptr;
        const char* szPackageName = nullptr;
        std::uint32_t nMessage = 0u;
        void* pObject = nullptr;
        std::uint32_t nParam1 = 0u;
        std::uint32_t nParam2 = 0u;
    };

    enum class ENotifyPhase : std::uint8_t
    {
        BeforeNative, AfterNative
    };

    struct SNotification
    {
        TItemHandle nItem = InvalidItem;
        ENotifyPhase ePhase = ENotifyPhase::BeforeNative;
        void* pScreen = nullptr;
        std::uint32_t nMessage = 0u;
        void* pObject = nullptr;
        std::uint32_t nParam1 = 0u;
        std::uint32_t nParam2 = 0u;
        bool bCustomItemSelected = false;
        bool bThisItemSelected = false;
    };

    // true consumes the activation; false allows native menu processing,
    // including the exit animation of a successfully prepared transition.
    using TActivate = bool (*)(void* pContext, const SAction& action);
    using TNotify = void (*)(void* pContext, const SNotification& notification);

    struct SItemDescriptor
    {
        const char* szId = nullptr;
        std::uint32_t nIconHash = 0u;
        std::uint32_t nLanguageHash = 0u;
        std::uint32_t nAuxiliaryHash = 0u;
        // Optional stock/custom icon BINKEY used as an ordering anchor. The
        // new item is moved immediately after it before native finalization.
        // Zero preserves append order.
        std::uint32_t nInsertAfterIconHash = 0u;
        // Optional direct FEng string in the active game's character map.
        // nullptr keeps the ordinary language-hash caption.
        const char* szSelectedLabel = nullptr;
        void* pContext = nullptr;
        TActivate pActivate = nullptr;
        TNotify pNotify = nullptr;
    };

    bool RegisterItem(const SItemDescriptor& descriptor, TItemHandle* pHandle = nullptr);
    bool Install(TLog pLog, TEnsureResources pEnsureResources = nullptr);
    bool PreparePackageSlots(void* pPackage);
    bool RememberItemFocusForNextStartup(TItemHandle nItem);
    void OnTextureResourceReady(std::uint32_t nTextureHash);

    bool IsInstalled() const
    {
        return m_bInstalled;
    }

    std::uint32_t ItemCount() const
    {
        return m_nItemCount;
    }

    bool IsItemOption(TItemHandle nItem, void* pOption) const;
    void* ItemOption(TItemHandle nItem) const;

    void* ActiveScreen() const
    {
        return m_pActiveMainMenuScreen;
    }

private:
    struct SRegisteredItem
    {
        SItemDescriptor descriptor{};
        void* pOption = nullptr;
        bool bPresentationLogged = false;
        bool bTextureResolved = false;
        bool bTextureUnavailableLogged = false;
        std::uint32_t nTextureResolvePolls = 0u;
    };

    using TScreenFactory = void*(CPA_CDECL*)(void* pConstructorData);
    using TScreenNotify = void(CPA_THISCALL*)(
        void* pScreen,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    using TScreenRefresh = void(CPA_THISCALL*)(void* pScreen);
    using TControllerTick = void(CPA_THISCALL*)(void* pController);
    using TBuildOptions = void(CPA_THISCALL*)(void* pScreen);
    using TGetLastButton = bool(CPA_CDECL*)(void* pPackageName);

    static void* CPA_CDECL CreateMainMenu(void* pConstructorData);
    static std::uint32_t CPA_FASTCALL ReactCustomItem(
        void* pOption,
        void* pEdx,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    static void CPA_FASTCALL NotifyMainMenu(
        void* pScreen,
        void* pEdx,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    static void CPA_FASTCALL RefreshMainMenu(void* pScreen, void* pEdx);
    static void CPA_FASTCALL TickMainMenuController(void* pController, void* pEdx);
    static void CPA_FASTCALL BuildMainMenuOptions(void* pScreen, void* pEdx);
    static bool CPA_CDECL FinalizeMainMenuOptions(void* pPackageName);

    bool InstallNativeBuildHooks();
    bool PrepareNextPackageSlot(void* pPackage);
    bool PreparePackageSlot(void* pPackage, std::uint32_t nOptionIndex);
    bool PrepareActivePackageSlot(std::uint32_t nOptionIndex);
    bool AddItem(void* pScreen, TItemHandle nItem, std::uint32_t nOptionIndex);
    bool PlaceItemAfterAnchor(TItemHandle nItem);
    bool ReplaceMainMenuVTable(void* pScreen);
    void* OnCreateMainMenu(void* pConstructorData);
    void OnBuildMainMenuOptions(void* pScreen);
    void OnBeforeMainMenuFinalize(void* pScreen, const char* szPackageName);
    std::uint32_t OnReactCustomItem(
        void* pOption,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    void OnMainMenuNotify(
        void* pScreen,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    void OnMainMenuRefresh(void* pScreen);
    void OnMainMenuControllerTick(void* pController);
    void RefreshPresentations(void* pScreen);
    void DispatchNotifications(
        ENotifyPhase ePhase,
        void* pScreen,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2,
        TItemHandle nSelectedItem
    );
    bool ActivateItem(
        TItemHandle nItem,
        void* pOption,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    TItemHandle FindItem(void* pOption) const;
    void Log(const char* szMessage) const;

    static CMainMenuFramework* s_pInstance;

    TLog m_pLog = nullptr;
    TEnsureResources m_pEnsureResources = nullptr;
    TScreenFactory m_pPreviousFactory = nullptr;
    TScreenNotify m_pPreviousNotify = nullptr;
    TScreenRefresh m_pPreviousRefresh = nullptr;
    TControllerTick m_pPreviousControllerTick = nullptr;
    TBuildOptions m_pPreviousBuildOptions = nullptr;
    TGetLastButton m_pPreviousGetLastButton = nullptr;
    void* m_pActiveMainMenuScreen = nullptr;
    void* m_pBuildingMainMenuScreen = nullptr;
    std::array<SRegisteredItem, MaximumItems> m_items{};
    std::array<void*, game::slot::IconOptionVirtualCount> m_optionVTable{};
    std::array<void*, game::slot::FrontendScreenVirtualCount> m_mainMenuVTable{};
    std::array<void*, game::slot::FrontendControllerVirtualCount> m_controllerVTable{};
    std::uint32_t m_nItemCount = 0u;
    std::uint32_t m_nPendingInitialButton = 0u;
    bool m_bInstalled = false;
};
} // namespace cpa::nfs
