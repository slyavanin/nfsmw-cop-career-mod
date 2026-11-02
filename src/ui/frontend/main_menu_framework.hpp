#pragma once
#include <NFSMODSDK/Game.MW05/Frontend/FEngScreenMetadata.h>
#include "platform/logger.hpp"
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/VirtualSlots.h>

#include <array>
#include <cstdint>
#include <string>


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
        native::IconOption* pOption = nullptr;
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
        native::IconScroller* pScreen = nullptr;
        std::uint32_t nMessage = 0u;
        void* pObject = nullptr;
        std::uint32_t nParam1 = 0u;
        std::uint32_t nParam2 = 0u;
        bool bCustomItemSelected = false;
        bool bThisItemSelected = false;
    };

    enum class InputDisposition
    {
        Consumed, ContinueNative
    };

    // ContinueNative also completes the exit animation of a prepared transition.
    using TActivate = InputDisposition (*)(void* pContext, const SAction& action);
    using TNotify = void (*)(void* pContext, const SNotification& notification);
    using TSelectedLabel = const char* (*)(void* pContext);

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
        // Optional presentation-only provider for the active language. The
        // returned text is copied immediately; no external string is retained.
        TSelectedLabel pSelectedLabel = nullptr;
    };

    struct SItemSnapshot
    {
        std::string id;
        std::string selectedLabel;
        bool hasSelectedLabel = false;
        std::uint32_t nIconHash = 0u;
        std::uint32_t nLanguageHash = 0u;
        std::uint32_t nAuxiliaryHash = 0u;
        std::uint32_t nInsertAfterIconHash = 0u;
        void* pContext = nullptr;
        TActivate pActivate = nullptr;
        TNotify pNotify = nullptr;
        TSelectedLabel pSelectedLabel = nullptr;

        SItemSnapshot() = default;
        explicit SItemSnapshot(const SItemDescriptor& descriptor);
        // String pointers borrow this snapshot until it is modified/destroyed.
        SItemDescriptor GetDescriptor() const;
    };

    // Frontend thread only. Changes apply at the next screen creation. Callback
    // code/context must remain alive through the old screen's lifetime, even
    // after unregistering an item. Strings are owned by independent snapshots.
    bool RegisterItem(const SItemDescriptor& descriptor, TItemHandle* pHandle = nullptr);
    bool ReadItem(TItemHandle handle, SItemSnapshot& snapshot) const;
    bool UpdateItem(TItemHandle handle, const SItemDescriptor& descriptor);
    bool UnregisterItem(TItemHandle handle);
    bool Install(TLog pLog, TEnsureResources pEnsureResources = nullptr);
    bool PreparePackageSlots(void* pPackage);
    bool RememberItemFocusForNextStartup(TItemHandle nItem);
    void RefreshTexturePresentation(std::uint32_t nTextureHash);

    bool IsInstalled() const
    {
        return m_bInstalled;
    }

    std::uint32_t GetItemCount() const
    {
        return m_nRegisteredCount;
    }

    bool IsItemOption(TItemHandle nItem, native::IconOption* pOption) const;
    native::IconOption* GetItemOption(TItemHandle nItem) const;

    native::IconScroller* GetActiveScreen() const
    {
        return m_pActiveMainMenuScreen;
    }

private:
    struct SRegisteredItem
    {
        SItemSnapshot snapshot{};
        TItemHandle handle = InvalidItem;
        std::uint64_t registrationOrder = 0;
        native::IconOption* pOption = nullptr;
        bool bPresentationLogged = false;
        bool bTextureResolved = false;
        bool bTextureUnavailableLogged = false;
        std::uint32_t nTextureResolvePolls = 0u;
    };

    struct SItemRegistration
    {
        SItemSnapshot snapshot{};
        std::uint32_t generation = 0u;
        bool occupied = false;
        std::uint64_t registrationOrder = 0;
    };

    bool ValidateDescriptor(const SItemDescriptor& descriptor, TItemHandle except = InvalidItem) const;
    bool IsRegisteredHandle(TItemHandle handle) const;
    std::uint32_t FindActiveIndex(TItemHandle handle) const;
    void SnapshotRegisteredItems();

    using TScreenFactory = native::IconScroller*(NFSMOD_CDECL*)(mw05::FEngScreenConstructorData* pConstructorData);
    using TScreenNotify = void(NFSMOD_THISCALL*)(
        native::IconScroller* pScreen,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    using TScreenRefresh = void(NFSMOD_THISCALL*)(native::IconScroller* pScreen);
    using TControllerTick = void(NFSMOD_THISCALL*)(native::IconScrollerController* pController);
    using TBuildOptions = void(NFSMOD_THISCALL*)(native::IconScroller* pScreen);
    using TGetLastButton = bool(NFSMOD_CDECL*)(void* pPackageName);

    static native::IconScroller* NFSMOD_CDECL CreateMainMenu(mw05::FEngScreenConstructorData* pConstructorData);
    static std::uint32_t NFSMOD_FASTCALL ReactCustomItem(
        native::IconOption* pOption,
        void* pEdx,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    static void NFSMOD_FASTCALL NotifyMainMenu(
        native::IconScroller* pScreen,
        void* pEdx,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    static void NFSMOD_FASTCALL RefreshMainMenu(native::IconScroller* pScreen, void* pEdx);
    static void NFSMOD_FASTCALL TickMainMenuController(native::IconScrollerController* pController, void* pEdx);
    static void NFSMOD_FASTCALL BuildMainMenuOptions(native::IconScroller* pScreen, void* pEdx);
    static bool NFSMOD_CDECL FinalizeMainMenuOptions(void* pPackageName);

    bool InstallNativeBuildHooks();
    bool PrepareNextPackageSlot(void* pPackage);
    bool PreparePackageSlot(void* pPackage, std::uint32_t nOptionIndex);
    bool PrepareActivePackageSlot(std::uint32_t nOptionIndex);
    bool AddItem(native::IconScroller* pScreen, TItemHandle nItem, std::uint32_t nOptionIndex);
    bool PlaceItemAfterAnchor(TItemHandle nItem);
    bool ReplaceMainMenuVTable(native::IconScroller* pScreen);
    native::IconScroller* OnCreateMainMenu(mw05::FEngScreenConstructorData* pConstructorData);
    void OnBuildMainMenuOptions(native::IconScroller* pScreen);
    void OnBeforeMainMenuFinalize(native::IconScroller* pScreen, const char* szPackageName);
    std::uint32_t OnReactCustomItem(
        native::IconOption* pOption,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    void OnMainMenuNotify(
        native::IconScroller* pScreen,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    void OnMainMenuRefresh(native::IconScroller* pScreen);
    void OnMainMenuControllerTick(native::IconScrollerController* pController);
    void RefreshPresentations(native::IconScroller* pScreen);
    void DispatchNotifications(
        ENotifyPhase ePhase,
        native::IconScroller* pScreen,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2,
        TItemHandle nSelectedItem
    );
    InputDisposition ActivateItem(
        TItemHandle nItem,
        native::IconOption* pOption,
        const char* szPackageName,
        std::uint32_t nMessage,
        void* pObject,
        std::uint32_t nParam1,
        std::uint32_t nParam2
    );
    // Internal dense index, never an externally visible generation handle.
    std::uint32_t FindOptionIndex(native::IconOption* pOption) const;
    void NFSLog(const char* szMessage) const;

    static CMainMenuFramework* s_pInstance;

    TLog m_pLog = nullptr;
    TEnsureResources m_pEnsureResources = nullptr;
    TScreenFactory m_pPreviousFactory = nullptr;
    TScreenNotify m_pPreviousNotify = nullptr;
    TScreenRefresh m_pPreviousRefresh = nullptr;
    TControllerTick m_pPreviousControllerTick = nullptr;
    TBuildOptions m_pPreviousBuildOptions = nullptr;
    TGetLastButton m_pPreviousGetLastButton = nullptr;
    native::IconScroller* m_pActiveMainMenuScreen = nullptr;
    native::IconScroller* m_pBuildingMainMenuScreen = nullptr;
    std::array<SRegisteredItem, MaximumItems> m_items{};
    std::array<SItemRegistration, MaximumItems> m_registeredItems{};
    std::array<void*, mw05::slot::IconOptionVirtualCount> m_optionVTable{};
    std::array<void*, mw05::slot::FrontendScreenVirtualCount> m_mainMenuVTable{};
    std::array<void*, mw05::slot::FrontendControllerVirtualCount> m_controllerVTable{};
    std::uint32_t m_nItemCount = 0u;
    std::uint32_t m_nRegisteredCount = 0u;
    TItemHandle m_pendingFocusItem = InvalidItem;
    std::uint64_t m_registryRevision = 0;
    std::uint64_t m_activeRevision = 0;
    std::uint32_t m_nPendingInitialButton = 0u;
    bool m_bInstalled = false;
};
} // namespace cpa::nfs
