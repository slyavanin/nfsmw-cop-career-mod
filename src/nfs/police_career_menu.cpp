#include "nfs/police_career_menu.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/game_memory.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{
namespace
{

constexpr char kMainMenuPackage[] = "MainMenu.fng";
constexpr char kMainMenuSubPackage[] = "MainMenu_Sub.fng";
// Russian.bin does not use UTF-8 or Windows-1251 for direct FE strings. Its
// 0x00039000 character map converts this compact game-specific byte encoding
// to UTF-16 before the frontend font renders it. Using the same bytes as the
// stock localized strings keeps a custom caption on the native text path.
constexpr char kPoliceCareerLabel[] =
    "\x9A\x81\x8A\x83\xB0\x83\x96"; // "Полиция"
static_assert(sizeof(kPoliceCareerLabel) == 8u);
constexpr char kMainMenuObjectFormat[] = "option_%u";
constexpr std::uint32_t kMaximumMainMenuOptionIndex = 64u;

// Dedicated texture from FRONTEND\PoliceCareerIcon.bin. This is a raw TPK so
// the stock global texture handler publishes both its BINKEY and pixel payload
// before the completion callback rebinds the image.
constexpr std::uint32_t kPoliceCareerIconHash = 0x508D9F58u;
// This stock hash is only a constructor fallback. The visible Russian label
// is applied after every native scroller refresh.
constexpr std::uint32_t kCareerLanguageHash = 0x5815A2B5u;

constexpr std::size_t kFactoryRecordSize = 8u;
constexpr std::size_t kFactoryNameOffset = 0u;
constexpr std::size_t kFactoryFunctionOffset = 4u;
constexpr std::size_t kScreenVirtualCount = 5u;
constexpr std::size_t kControllerVirtualCount = 17u;
constexpr std::size_t kOptionVirtualCount = 2u;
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
    if (!GameMemory::IsReadable(pCall, 5u) ||
        pCall[0] != 0xE8u || !pReplacement || !ppPreviousTarget)
    {
        return false;
    }
    std::int32_t nCurrentDisplacement = 0;
    std::memcpy(
        &nCurrentDisplacement, pCall + 1u,
        sizeof(nCurrentDisplacement));
    void* const pPreviousTarget =
        pCall + 5u + nCurrentDisplacement;
    if (!IsExecutableFunction(pPreviousTarget))
    {
        return false;
    }
    const std::intptr_t nReplacementDisplacement =
        reinterpret_cast<std::intptr_t>(pReplacement) -
        reinterpret_cast<std::intptr_t>(pCall + 5u);
    if (nReplacementDisplacement < INT32_MIN ||
        nReplacementDisplacement > INT32_MAX)
    {
        return false;
    }
    const auto nNewDisplacement =
        static_cast<std::int32_t>(nReplacementDisplacement);
    DWORD nOldProtection = 0;
    if (!VirtualProtect(
            pCall, 5u, PAGE_EXECUTE_READWRITE,
            &nOldProtection))
    {
        return false;
    }
    std::memcpy(
        pCall + 1u, &nNewDisplacement,
        sizeof(nNewDisplacement));
    DWORD nIgnoredProtection = 0;
    VirtualProtect(
        pCall, 5u, nOldProtection,
        &nIgnoredProtection);
    FlushInstructionCache(GetCurrentProcess(), pCall, 5u);
    *ppPreviousTarget = pPreviousTarget;
    return true;
}

} // namespace

CPoliceCareerMenu* CPoliceCareerMenu::s_pInstance = nullptr;

bool CPoliceCareerMenu::Install(
    TLog pLog,
    TEnsureIconResource pEnsureIconResource)
{
    m_pLog = pLog;
    m_pEnsureIconResource = pEnsureIconResource;
    auto* pRecord = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::global::FEngScreenFactoryTableBegin));
    if (!GameMemory::IsReadable(pRecord, kFactoryRecordSize))
    {
        Log("Police Career menu unavailable: frontend factory record unreadable");
        return false;
    }

    const auto* szPackageName = *reinterpret_cast<const char* const*>(
        pRecord + kFactoryNameOffset);
    if (!GameMemory::IsReadable(szPackageName, sizeof(kMainMenuPackage)) ||
        std::memcmp(
            szPackageName, kMainMenuPackage,
            sizeof(kMainMenuPackage)) != 0)
    {
        Log("Police Career menu unavailable: MainMenu.fng registry signature mismatch");
        return false;
    }

    auto* pFactoryField = reinterpret_cast<TScreenFactory*>(
        pRecord + kFactoryFunctionOffset);
    const TScreenFactory pCurrentFactory = *pFactoryField;
    if (pCurrentFactory == &CreateMainMenu)
    {
        if (s_pInstance == this)
        {
            m_bInstalled = true;
            return true;
        }
        Log("Police Career menu unavailable: foreign wrapper collision detected");
        return false;
    }
    if (!IsExecutableFunction(
            reinterpret_cast<const void*>(pCurrentFactory)))
    {
        Log("Police Career menu unavailable: active MainMenu factory is not executable");
        return false;
    }

    const auto pDestructor = reinterpret_cast<void*>(
        GameMemory::Rebase(
            game::address::function::DestroyMainMenuIconOption));
    if (!IsExecutableFunction(pDestructor))
    {
        Log("Police Career menu unavailable: IconOption destructor is invalid");
        return false;
    }
    m_optionVTable[0] = pDestructor;
    m_optionVTable[1] = reinterpret_cast<void*>(&ReactPoliceCareer);

    m_pPreviousFactory = pCurrentFactory;
    s_pInstance = this;
    DWORD nOldProtection = 0;
    if (!VirtualProtect(
            pFactoryField, sizeof(*pFactoryField),
            PAGE_READWRITE, &nOldProtection))
    {
        s_pInstance = nullptr;
        m_pPreviousFactory = nullptr;
        Log("Police Career menu unavailable: MainMenu factory record is protected");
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
        Log("Police Career menu unavailable: native UIMain build hooks failed");
        return false;
    }

    m_bInstalled = true;
    Log("Police Career installed in the native UIMain build/finalization path");
    return true;
}

bool CPoliceCareerMenu::InstallNativeBuildHooks()
{
    auto* const pBuildCall = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::callsite::UIMainBuildOptions));
    auto* const pFinalizeCall = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::callsite::UIMainFinalizeOptions));
    if (!GameMemory::IsReadable(pBuildCall, 5u) ||
        !GameMemory::IsReadable(pFinalizeCall, 5u) ||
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
        Log("Police Career chained an existing MainMenu build hook");
    }
    return true;
}

bool CPoliceCareerMenu::PrepareMainMenuPackage(
    void* pPackage, std::uint32_t nOptionIndex)
{
    if (!GameMemory::IsReadable(
            pPackage,
            game::layout::FEPackageObjectTail +
                sizeof(void*)))
    {
        return false;
    }
    const auto* szPackageName = game::Field<const char*>(
        pPackage, game::layout::FEPackageName);
    if (!GameMemory::IsReadable(
            szPackageName, sizeof(kMainMenuPackage)) ||
        lstrcmpiA(szPackageName, kMainMenuPackage) != 0)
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
        Log("Police Career visual slot unavailable: FEPackage helpers are invalid");
        return false;
    }

    if (nOptionIndex < 1u ||
        nOptionIndex > kMaximumMainMenuOptionIndex)
    {
        Log("Police Career visual slot unavailable: controller index is invalid");
        return false;
    }
    char szPoliceObjectName[32]{};
    wsprintfA(
        szPoliceObjectName,
        kMainMenuObjectFormat,
        static_cast<unsigned>(nOptionIndex));
    const std::uint32_t nPoliceObjectHash =
        pHash(szPoliceObjectName);
    if (pFindObject(pPackage, nPoliceObjectHash))
    {
        char szLine[128]{};
        wsprintfA(
            szLine,
            "Police Career visual slot option_%u already present",
            static_cast<unsigned>(nOptionIndex));
        Log(szLine);
        return true;
    }
    void* pCloneTarget = nullptr;
    std::uint32_t nCloneSourceIndex = nOptionIndex;
    char szCloneSourceName[32]{};
    while (!pCloneTarget && nCloneSourceIndex > 1u)
    {
        --nCloneSourceIndex;
        wsprintfA(
            szCloneSourceName,
            kMainMenuObjectFormat,
            static_cast<unsigned>(nCloneSourceIndex));
        pCloneTarget = pFindObject(
            pPackage, pHash(szCloneSourceName));
    }
    if (!GameMemory::IsReadable(
            pCloneTarget, game::layout::FEObjectSize))
    {
        Log("Police Career visual slot unavailable: no preceding option image was found");
        return false;
    }
    const auto pClone = GameMemory::VirtualFunction<TClone>(
        pCloneTarget, 1u);
    if (!pClone || !IsExecutableFunction(
            reinterpret_cast<const void*>(pClone)))
    {
        Log("Police Career visual slot unavailable: option clone method is invalid");
        return false;
    }

    void* pCloneObject = pClone(pCloneTarget, false);
    if (!GameMemory::IsReadable(
            pCloneObject, game::layout::FEObjectSize))
    {
        Log("Police Career visual slot unavailable: option image clone failed");
        return false;
    }

    game::Field<std::uint32_t>(
        pCloneObject, game::layout::FEObjectNameHash) =
        nPoliceObjectHash;
    game::Field<void*>(
        pCloneObject, game::layout::FEObjectCached) = nullptr;

    // Insert immediately after the nearest preceding option, preserving both
    // directions of the package object list. Unlimiter's FNGFix uses the same
    // clone/name-hash strategy; updating the reverse link and tail closes its
    // edge cases.
    void* pNext = game::Field<void*>(
        pCloneTarget, game::layout::FEObjectNext);
    game::Field<void*>(
        pCloneObject, game::layout::FEObjectPrevious) =
        pCloneTarget;
    game::Field<void*>(
        pCloneObject, game::layout::FEObjectNext) = pNext;
    game::Field<void*>(
        pCloneTarget, game::layout::FEObjectNext) =
        pCloneObject;
    if (GameMemory::IsReadable(
            pNext,
            game::layout::FEObjectPrevious +
                sizeof(void*)))
    {
        game::Field<void*>(
            pNext, game::layout::FEObjectPrevious) =
            pCloneObject;
    }
    if (game::Field<void*>(
            pPackage,
            game::layout::FEPackageObjectTail) ==
        pCloneTarget)
    {
        game::Field<void*>(
            pPackage,
            game::layout::FEPackageObjectTail) =
            pCloneObject;
    }
    ++game::Field<std::uint32_t>(
        pPackage, game::layout::FEPackageObjectCount);

    // The package has already completed Startup. Re-running its global
    // resource and mouse-state builders here invalidates the FEObjects which
    // the stock and Extra Options IconOptions have already bound, making all
    // existing icons disappear. The cloned object is already a fully formed
    // runtime FE image; linking it into the intrusive object list is enough
    // for FindObjectByHash and IconOption::BindObject.
    if (!pFindObject(pPackage, nPoliceObjectHash))
    {
        Log("Police Career visual slot unavailable: cloned option was not indexed");
        return false;
    }
    char szLine[160]{};
    wsprintfA(
        szLine,
        "Police Career visual slot option_%u cloned from option_%u and linked",
        static_cast<unsigned>(nOptionIndex),
        static_cast<unsigned>(nCloneSourceIndex));
    Log(szLine);
    return true;
}

bool CPoliceCareerMenu::PrepareNextMainMenuPackageSlot(
    void* pPackage)
{
    if (!GameMemory::IsReadable(
            pPackage,
            game::layout::FEPackageObjectTail + sizeof(void*)))
    {
        return false;
    }
    using THash = std::uint32_t(CPA_CDECL*)(const char* szText);
    using TFindObject = void*(CPA_THISCALL*)(
        void* pPackage, std::uint32_t nHash);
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

    for (std::uint32_t nOptionIndex = 1u;
         nOptionIndex <= kMaximumMainMenuOptionIndex;
         ++nOptionIndex)
    {
        char szObjectName[32]{};
        wsprintfA(
            szObjectName, kMainMenuObjectFormat,
            static_cast<unsigned>(nOptionIndex));
        if (!pFindObject(pPackage, pHash(szObjectName)))
        {
            return PrepareMainMenuPackage(
                pPackage, nOptionIndex);
        }
    }
    Log("Police Career visual slot unavailable: MainMenu option range exhausted");
    return false;
}

void* CPA_CDECL CPoliceCareerMenu::CreateMainMenu(
    void* pConstructorData)
{
    return s_pInstance
        ? s_pInstance->OnCreateMainMenu(pConstructorData)
        : nullptr;
}

std::uint32_t CPA_FASTCALL CPoliceCareerMenu::ReactPoliceCareer(
    void* pOption, void*, const char* szPackageName,
    std::uint32_t nMessage, void* pObject,
    std::uint32_t nParam1, std::uint32_t nParam2)
{
    return s_pInstance
        ? s_pInstance->OnPoliceCareerReact(
              pOption, szPackageName, nMessage,
              pObject, nParam1, nParam2)
        : 0u;
}

void CPA_FASTCALL CPoliceCareerMenu::NotifyMainMenu(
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

void CPA_FASTCALL CPoliceCareerMenu::RefreshMainMenu(
    void* pScreen, void*)
{
    if (s_pInstance)
    {
        s_pInstance->OnMainMenuRefresh(pScreen);
    }
}

void CPA_FASTCALL CPoliceCareerMenu::BuildMainMenuOptions(
    void* pScreen, void*)
{
    if (s_pInstance)
    {
        s_pInstance->OnBuildMainMenuOptions(pScreen);
    }
}

bool CPA_CDECL CPoliceCareerMenu::FinalizeMainMenuOptions(
    void* pPackage)
{
    if (!s_pInstance ||
        !s_pInstance->m_pPreviousGetLastButton)
    {
        return false;
    }
    s_pInstance->OnBeforeMainMenuFinalize(
        s_pInstance->m_pBuildingMainMenuScreen,
        static_cast<const char*>(pPackage));
    return s_pInstance->m_pPreviousGetLastButton(pPackage);
}

void CPA_FASTCALL CPoliceCareerMenu::TickMainMenuController(
    void* pController, void*)
{
    if (s_pInstance)
    {
        s_pInstance->OnMainMenuControllerTick(pController);
    }
}

void* CPoliceCareerMenu::OnCreateMainMenu(
    void* pConstructorData)
{
    if (!m_pPreviousFactory)
    {
        return nullptr;
    }
    // This factory runs on the main frontend thread and also covers the case
    // where MainMenu.fng completed Startup before the delayed ASI hooks were
    // installed.
    if (m_pEnsureIconResource)
    {
        m_pEnsureIconResource();
    }
    m_pPoliceCareerOption = nullptr;
    m_pActiveMainMenuScreen = nullptr;
    m_pBuildingMainMenuScreen = nullptr;
    m_bCareerSwitchPending = false;
    m_bPolicePresentationLogged = false;
    void* pScreen = m_pPreviousFactory(pConstructorData);
    if (!GameMemory::IsReadable(
            pScreen, game::layout::UIMainSize))
    {
        Log("Police Career option skipped: MainMenu factory returned an invalid screen");
        return pScreen;
    }
    m_pActiveMainMenuScreen = pScreen;
    if (!GameMemory::IsReadable(
            m_pPoliceCareerOption,
            game::layout::IconOptionSize))
    {
        Log("Police Career option skipped: native BuildOptions injection did not complete");
        return pScreen;
    }
    if (!ReplaceMainMenuVTable(pScreen))
    {
        Log("Police Career option added, but MainMenu callbacks could not be wrapped");
        return pScreen;
    }
    // The screen is commonly constructed before the asynchronous standalone
    // TPK has completed. Apply the label now, and apply the texture as well
    // when the resource was already available.
    RefreshPoliceCareerPresentation(pScreen);
    Log("Police Career option finalized by the stock MainMenu controller");
    return pScreen;
}

void CPoliceCareerMenu::OnBuildMainMenuOptions(
    void* pScreen)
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

bool CPoliceCareerMenu::OnBeforeMainMenuFinalize(
    void* pScreen, const char* szPackageName)
{
    if (!GameMemory::IsReadable(
            pScreen, game::layout::UIMainSize))
    {
        return false;
    }
    const std::uint32_t nOptionIndex =
        game::Field<std::uint32_t>(
            pScreen,
            game::layout::IconScrollerNextOptionIndex);
    if (!GameMemory::IsReadable(
            szPackageName, sizeof(kMainMenuPackage)) ||
        lstrcmpiA(szPackageName, kMainMenuPackage) != 0 ||
        // The FEPackage startup hook normally creates this slot before the
        // renderer builds its object graph. Resolve the live package here so
        // AddOption sees the exact option index chosen by preceding mods.
        !PrepareActiveMainMenuPackage(nOptionIndex) ||
        !AddPoliceCareerOption(pScreen, nOptionIndex))
    {
        Log("Police Career option skipped before native MainMenu finalization");
        return false;
    }
    m_pActiveMainMenuScreen = pScreen;
    char szLine[160]{};
    wsprintfA(
        szLine,
        "Police Career option_%u inserted before stock controller finalization",
        static_cast<unsigned>(nOptionIndex));
    Log(szLine);
    return true;
}

bool CPoliceCareerMenu::PrepareActiveMainMenuPackage(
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
    return PrepareMainMenuPackage(
        pFindPackage(*pManager, kMainMenuPackage),
        nOptionIndex);
}

void CPoliceCareerMenu::OnIconResourceReady()
{
    // ResourceFile completion callbacks run on the frontend main thread.
    // Rebind the already-created FE image now that the texture hash is in the
    // live TPK registry; merely marking the archive ready leaves the object's
    // earlier failed lookup blank for the lifetime of this MainMenu screen.
    if (!GameMemory::IsReadable(
            m_pActiveMainMenuScreen,
            game::layout::UIMainSize))
    {
        return;
    }

    // ResourceFile completion and bChunk/TPK publication are not the same
    // event. Poll the renderer's own GetTextureInfo registry and only dirty
    // the FE image after the custom BINKEY is actually discoverable there.
    m_nPoliceTextureResolvePolls = 600u;
    RefreshPoliceCareerPresentation(m_pActiveMainMenuScreen);
    Log("Police Career icon archive complete; waiting for native TPK publication");
}

bool CPoliceCareerMenu::AddPoliceCareerOption(
    void* pScreen, std::uint32_t nOptionIndex)
{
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
    const auto pSetTexture =
        RebasedFunction<TSetTexture>(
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
        Log("Police Career early AddOption failed: native helper address invalid");
        return false;
    }

    void* pOption = pAllocate(game::layout::IconOptionSize);
    if (!pOption)
    {
        Log("Police Career early AddOption failed: GameAllocate returned null");
        return false;
    }
    pOption = pConstruct(
        pOption, kPoliceCareerIconHash,
        kCareerLanguageHash, 0u);
    if (!GameMemory::IsReadable(
            pOption, game::layout::IconOptionSize))
    {
        Log("Police Career early AddOption failed: ConstructIconOption returned invalid object");
        return false;
    }
    *reinterpret_cast<void***>(pOption) =
        m_optionVTable.data();
    void* const pBoundObject =
        pAddOption(pScreen, pOption);
    if (!pBoundObject)
    {
        // IconScroller's native AddOption path destroys pOption itself when
        // option_N is absent. Never retain or inspect that freed pointer.
        m_pPoliceCareerOption = nullptr;
        char szLine[128]{};
        wsprintfA(
            szLine,
            "Police Career option rejected: option_%u FE image is absent",
            static_cast<unsigned>(nOptionIndex));
        Log(szLine);
        return false;
    }
    // The cloned FE image retains the previous carousel slot's texture even
    // after IconOption::AddOption binds it. Assign the dedicated texture to
    // the actual bound object so the police glyph is visible immediately.
    pSetTexture(pBoundObject, kPoliceCareerIconHash);
    m_pPoliceCareerOption = pOption;
    return true;
}

bool CPoliceCareerMenu::IsPoliceCareerOption(
    void* pOption) const
{
    if (pOption == m_pPoliceCareerOption)
    {
        return true;
    }
    return GameMemory::IsReadable(
               pOption,
               game::layout::IconOptionIconHash +
                   sizeof(std::uint32_t)) &&
        game::Field<std::uint32_t>(
            pOption,
            game::layout::IconOptionIconHash) ==
            kPoliceCareerIconHash;
}

void CPoliceCareerMenu::RefreshPoliceCareerPresentation(
    void* pScreen)
{
    if (!GameMemory::IsReadable(
            m_pPoliceCareerOption,
            game::layout::IconOptionSize))
    {
        return;
    }

    using TSetTexture = void(CPA_CDECL*)(
        void* pObject, std::uint32_t nTextureHash);
    using TGetTextureInfo = void*(CPA_CDECL*)(
        std::uint32_t nTextureHash,
        int nReturnDefault,
        int nIncludeUnloadedTextures);
    const auto pSetTexture = RebasedFunction<TSetTexture>(
        game::address::function::FEngSetObjectTexture);
    const auto pGetTextureInfo = RebasedFunction<TGetTextureInfo>(
        game::address::function::GetTextureInfo);
    void* const pBoundObject = game::Field<void*>(
        m_pPoliceCareerOption,
        game::layout::IconOptionBoundObject);
    if (GameMemory::IsReadable(
            pBoundObject, game::layout::FEObjectSize) &&
        IsExecutableFunction(
            reinterpret_cast<const void*>(pSetTexture)))
    {
        if (!m_bPoliceTextureResolved &&
            m_nPoliceTextureResolvePolls != 0u &&
            IsExecutableFunction(
                reinterpret_cast<const void*>(pGetTextureInfo)))
        {
            --m_nPoliceTextureResolvePolls;
            void* const pPoliceTexture = pGetTextureInfo(
                kPoliceCareerIconHash, 0, 0);
            if (GameMemory::IsReadable(pPoliceTexture, 0x28u) &&
                game::Field<std::uint32_t>(
                    pPoliceTexture, 0x24u) ==
                    kPoliceCareerIconHash)
            {
                m_bPoliceTextureResolved = true;
                m_bPoliceTextureUnavailableLogged = false;
                // Force the renderer to resolve the newly published TPK
                // without touching the controller-owned visual state.
                pSetTexture(pBoundObject, 0u);
                pSetTexture(
                    pBoundObject, kPoliceCareerIconHash);
                char szLine[128]{};
                wsprintfA(
                    szLine,
                    "Police Career texture resolved by GetTextureInfo at %p",
                    pPoliceTexture);
                Log(szLine);
            }
            else if (m_nPoliceTextureResolvePolls == 0u &&
                     !m_bPoliceTextureUnavailableLogged)
            {
                Log("Police Career texture did not reach the loaded TPK registry");
                m_bPoliceTextureUnavailableLogged = true;
            }
        }
        pSetTexture(pBoundObject, kPoliceCareerIconHash);
    }

    if (!GameMemory::IsReadable(
            pScreen,
            game::layout::IconScrollerPrimaryText + sizeof(void*)) ||
        !IsPoliceCareerOption(game::Field<void*>(
            pScreen,
            game::layout::IconScrollerCurrentOption)))
    {
        return;
    }
    void* const pText = game::Field<void*>(
        pScreen, game::layout::IconScrollerPrimaryText);
    if (!GameMemory::IsReadable(
            pText,
            game::layout::FEObjectRenderState + sizeof(void*)))
    {
        return;
    }
    using TSetText = int(CPA_CDECL*)(
        const char* szPackageName, void* pText,
        const char* szFormat, ...);
    const auto pSetText = RebasedFunction<TSetText>(
        game::address::function::FEngSetFormattedText);
    const char* const szPackageName = game::Field<const char*>(
        pScreen,
        game::layout::FrontendScreenPackageName);
    if (!IsExecutableFunction(
            reinterpret_cast<const void*>(pSetText)) ||
        !GameMemory::IsReadable(
            szPackageName, sizeof(kMainMenuPackage)))
    {
        return;
    }
    pSetText(
        szPackageName, pText,
        "%s", kPoliceCareerLabel);
    if (!m_bPolicePresentationLogged)
    {
        char szLine[160]{};
        wsprintfA(
            szLine,
            "Police Career native icon active: object=%p texture=%08X",
            pBoundObject,
            static_cast<unsigned>(kPoliceCareerIconHash));
        Log(szLine);
        m_bPolicePresentationLogged = true;
    }
}

bool CPoliceCareerMenu::ReplaceMainMenuVTable(
    void* pScreen)
{
    auto** pCurrentVTable =
        *reinterpret_cast<void***>(pScreen);
    if (!GameMemory::IsReadable(
            pCurrentVTable,
            kScreenVirtualCount * sizeof(void*)))
    {
        return false;
    }
    for (std::size_t nSlot = 0;
         nSlot < kScreenVirtualCount; ++nSlot)
    {
        if (!IsExecutableFunction(pCurrentVTable[nSlot]))
        {
            return false;
        }
        m_mainMenuVTable[nSlot] = pCurrentVTable[nSlot];
    }
    m_pPreviousNotify =
        reinterpret_cast<TScreenNotify>(
            m_mainMenuVTable[kNotifySlot]);
    m_pPreviousRefresh =
        reinterpret_cast<TScreenRefresh>(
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
    auto** pCurrentControllerVTable =
        *reinterpret_cast<void***>(pController);
    if (!GameMemory::IsReadable(
            pCurrentControllerVTable,
            kControllerVirtualCount * sizeof(void*)))
    {
        return false;
    }
    for (std::size_t nSlot = 0;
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

std::uint32_t CPoliceCareerMenu::OnPoliceCareerReact(
    void* pOption, const char* szPackageName,
    std::uint32_t nMessage, void* pObject,
    std::uint32_t nParam1, std::uint32_t nParam2)
{
    // This callback exists only in the Police Career option's private
    // two-entry vtable, so an additional pointer comparison is unnecessary
    // and breaks when more than one MainMenu screen instance is alive.
    if (nMessage == game::feng_message::ButtonPressed)
    {
        ActivatePoliceCareerRoute(
            pOption, szPackageName, pObject,
            nParam1, nParam2);
    }
    return 0u;
}

void CPoliceCareerMenu::OnMainMenuNotify(
    void* pScreen, std::uint32_t nMessage,
    void* pObject, std::uint32_t nParam1,
    std::uint32_t nParam2)
{
    const bool bAccept =
        nMessage == game::feng_message::PadAccept ||
        nMessage == game::feng_message::ButtonPressed;
    const bool bHasCurrentOption =
        GameMemory::IsReadable(
            pScreen,
            game::layout::IconScrollerCurrentOption +
                sizeof(void*));
    const bool bPoliceCareerSelected =
        bAccept && bHasCurrentOption &&
        IsPoliceCareerOption(
            game::Field<void*>(
                pScreen,
                game::layout::IconScrollerCurrentOption));
    if (bPoliceCareerSelected)
    {
        // UIMain receives PAD_ACCEPT before dispatching BUTTON_PRESSED to the
        // option. Setting the ordinary Career route here is a safe fallback
        // even if another frontend mod interferes with the option callback.
        ActivatePoliceCareerRoute(
            m_pPoliceCareerOption,
            game::Field<const char*>(
                pScreen,
                game::layout::FrontendScreenPackageName),
            pObject, nParam1, nParam2);
    }
    else if (bAccept && bHasCurrentOption)
    {
        // A stock Career selection must never inherit a Police Career intent
        // retained while the frontend recreated MainMenu behind its submenu.
        m_bPoliceCareerIntent = false;
        m_bCareerSwitchPending = false;
    }
    if (nMessage == game::feng_message::PadBack)
    {
        m_bPoliceCareerIntent = false;
        m_bCareerSwitchPending = false;
    }

    if (m_pPreviousNotify)
    {
        m_pPreviousNotify(
            pScreen, nMessage, pObject,
            nParam1, nParam2);
    }
    RefreshPoliceCareerPresentation(pScreen);
    if (m_bCareerSwitchPending)
    {
        m_bCareerSwitchPending = false;
        SwitchToCareerSubMenu();
    }
}

void CPoliceCareerMenu::OnMainMenuRefresh(
    void* pScreen)
{
    if (m_pPreviousRefresh)
    {
        m_pPreviousRefresh(pScreen);
    }
    RefreshPoliceCareerPresentation(pScreen);
}

void CPoliceCareerMenu::OnMainMenuControllerTick(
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
        // CurrentOption is finalized by the native tick.  Applying the
        // presentation afterwards keeps the custom caption and texture in
        // lockstep with keyboard, gamepad and mouse navigation.
        RefreshPoliceCareerPresentation(pScreen);
    }
}

bool CPoliceCareerMenu::ActivatePoliceCareerRoute(
    void* pOption, const char* szPackageName,
    void* pObject, std::uint32_t nParam1,
    std::uint32_t nParam2)
{
    using TStockCareerReact = void(CPA_THISCALL*)(
        void* pOption, const char* szPackageName,
        std::uint32_t nMessage, void* pObject,
        std::uint32_t nParam1, std::uint32_t nParam2);
    const auto pStockCareerReact =
        RebasedFunction<TStockCareerReact>(
            game::address::function::UIMainCareerOptionReact);
    if (!IsExecutableFunction(
            reinterpret_cast<const void*>(pStockCareerReact)))
    {
        Log("Police Career transition failed: stock Career handler unavailable");
        m_bPoliceCareerIntent = false;
        return false;
    }
    pStockCareerReact(
        pOption, szPackageName,
        game::feng_message::ButtonPressed,
        pObject, nParam1, nParam2);
    if (!m_bPoliceCareerIntent)
    {
        Log("Police Career selected; stock Career handler invoked");
    }
    m_bPoliceCareerIntent = true;
    m_bCareerSwitchPending = true;
    return true;
}

bool CPoliceCareerMenu::SwitchToCareerSubMenu()
{
    auto** pManager = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::FEngManager));
    if (!GameMemory::IsReadable(pManager) || !*pManager)
    {
        Log("Police Career transition failed: FEng manager unavailable");
        return false;
    }
    using TSwitchScreen = void(CPA_THISCALL*)(
        void* pManager, const char* szPackageName,
        std::uint32_t nArgument1,
        std::uint32_t nArgument2, bool bInGame);
    const auto pSwitchScreen = RebasedFunction<TSwitchScreen>(
        game::address::function::FEngSwitchScreen);
    if (!IsExecutableFunction(
            reinterpret_cast<const void*>(pSwitchScreen)))
    {
        Log("Police Career transition failed: screen switch function unavailable");
        return false;
    }
    pSwitchScreen(
        *pManager, kMainMenuSubPackage,
        0u, 0u, false);
    Log("Police Career switched to the stock Career submenu");
    return true;
}

void CPoliceCareerMenu::Log(
    const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

} // namespace cpa::nfs
