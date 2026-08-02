#include "nfs/police_career_menu.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/game_memory.hpp"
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

struct TMainMenuCarouselStyle
{
    float fSize;
    std::uint8_t nAlpha;
};

// Stationary MainMenu values captured from the stock option render states.
// speed.exe's carousel path calls FEngSetObjectSize at 0x005155E0 from
// 0x005737E5.  The exact IEEE-754 values below are what that path leaves on
// the selected, near, and far stock images after animation settles.
constexpr TMainMenuCarouselStyle kMainMenuCarouselStyles[] = {
    {64.0f, 0xFFu},
    {0x1.536202p+5f, 0xA9u}, // bits 0x4229B101 = 42.422855
    {0x1.4D880Cp+4f, 0x53u}, // bits 0x41A6C406 = 20.845715
};
constexpr std::uint32_t kMaximumVisiblePoliceDistance = 2u;
constexpr std::uint32_t kMaximumTrackedPoliceDistance = 3u;
constexpr std::uint32_t kPoliceSelectionAnimationDurationMs = 320u;
constexpr std::uint32_t kHiddenPolicePresentationMode = 3u;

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

    m_bInstalled = true;
    Log("Police Career MainMenu factory wrapper installed");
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
    void* pScreen = m_pPreviousFactory(pConstructorData);
    m_pPoliceCareerOption = nullptr;
    m_pActiveMainMenuScreen = nullptr;
    m_bCareerSwitchPending = false;
    m_bPolicePresentationLogged = false;
    m_bPolicePresentationInitialized = false;
    m_nPolicePresentationMode = 0xFFFFFFFFu;
    m_nPoliceSelectionAnimationStart = 0u;
    m_fPoliceAnimationStartSize = 0.0f;
    m_nPoliceAnimationStartAlpha = 0u;
    if (!GameMemory::IsReadable(
            pScreen, game::layout::UIMainSize))
    {
        Log("Police Career option skipped: MainMenu factory returned an invalid screen");
        return pScreen;
    }
    m_pActiveMainMenuScreen = pScreen;
    const std::uint32_t nOptionIndex =
        game::Field<std::uint32_t>(
            pScreen,
            game::layout::IconScrollerNextOptionIndex);
    if (!PrepareActiveMainMenuPackage(nOptionIndex))
    {
        Log("Police Career option skipped: required visual slot could not be prepared");
        return pScreen;
    }
    // Validate and wrap the screen before handing a new actionable option to
    // its controller. If allocation/binding then fails, the wrapper remains a
    // transparent pass-through; the inverse order could leave a dead button.
    if (!ReplaceMainMenuVTable(pScreen) ||
        !AddPoliceCareerOption(pScreen, nOptionIndex))
    {
        Log("Police Career option skipped: native MainMenu extension failed");
        return pScreen;
    }
    // The screen is commonly constructed before the asynchronous standalone
    // TPK has completed. Apply the label now, and apply the texture as well
    // when the resource was already available.
    RefreshPoliceCareerPresentation(pScreen);
    Log("Police Career option added to MainMenu.fng");
    return pScreen;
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

bool CPoliceCareerMenu::PrepareActiveMainMenuPackage(
    std::uint32_t nOptionIndex)
{
    auto** pManager = reinterpret_cast<void**>(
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
        return false;
    }

    void* pOption = pAllocate(game::layout::IconOptionSize);
    if (!pOption)
    {
        return false;
    }
    pOption = pConstruct(
        pOption, kPoliceCareerIconHash,
        kCareerLanguageHash, 0u);
    if (!GameMemory::IsReadable(
            pOption, game::layout::IconOptionSize))
    {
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
    if (!MovePoliceCareerInsideCarousel(
            pScreen, pOption, pBoundObject))
    {
        Log("Police Career option rejected: carousel boundary adjustment failed");
        m_pPoliceCareerOption = nullptr;
        return false;
    }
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
    void* pBoundObject = game::Field<void*>(
        m_pPoliceCareerOption,
        game::layout::IconOptionBoundObject);
    if (GameMemory::IsReadable(
            pBoundObject,
            game::layout::FEObjectSize) &&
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
            const bool bPoliceTextureLoaded =
                GameMemory::IsReadable(pPoliceTexture, 0x28u) &&
                game::Field<std::uint32_t>(pPoliceTexture, 0x24u) ==
                    kPoliceCareerIconHash;
            if (bPoliceTextureLoaded)
            {
                m_bPoliceTextureResolved = true;
                m_bPoliceTextureUnavailableLogged = false;
                // The pre-publication assignment already left this hash at
                // FEObject+0x24. Transition through zero so 0x515B90 sets the
                // renderer dirty flags for a real post-publication lookup.
                pSetTexture(pBoundObject, 0u);
                pSetTexture(pBoundObject, kPoliceCareerIconHash);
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
                void* const pUnloadedPoliceTexture = pGetTextureInfo(
                    kPoliceCareerIconHash, 0, 1);
                void* const pStockTexture = pGetTextureInfo(
                    0x03704F3Du, 0, 0);
                char szLine[192]{};
                wsprintfA(
                    szLine,
                    "Police Career texture did not reach loaded TPK registry; unloaded=%p stock=%p",
                    pUnloadedPoliceTexture,
                    pStockTexture);
                Log(szLine);
                m_bPoliceTextureUnavailableLogged = true;
            }
        }
        // Stock refreshes can restore the resource inherited from the cloned
        // option_N object. Reassert the dedicated texture on the FE image.
        pSetTexture(pBoundObject, kPoliceCareerIconHash);
    }

    if (!GameMemory::IsReadable(
            pScreen,
            game::layout::IconScrollerPrimaryText + sizeof(void*)))
    {
        return;
    }

    void* const pCurrentOption = game::Field<void*>(
        pScreen, game::layout::IconScrollerCurrentOption);
    if (!GameMemory::IsReadable(
            pCurrentOption, game::layout::IconOptionSize))
    {
        return;
    }
    const bool bPoliceSelected = IsPoliceCareerOption(pCurrentOption);
    std::uint32_t nPoliceDistance = 0u;
    bool bPoliceToNext = false;

    const auto pOptionFromLink = [](void* pLink) -> void*
    {
        return static_cast<std::uint8_t*>(pLink) -
            game::layout::IconOptionNextLink;
    };
    const auto pStepOption = [pOptionFromLink](
        void* pOption, bool bNext) -> void*
    {
        if (!GameMemory::IsReadable(
                pOption, game::layout::IconOptionSize))
        {
            return nullptr;
        }
        void* const pLink = game::Field<void*>(
            pOption,
            bNext
                ? game::layout::IconOptionNextLink
                : game::layout::IconOptionPreviousLink);
        if (!GameMemory::IsReadable(pLink, 2u * sizeof(void*)))
        {
            return nullptr;
        }
        return pOptionFromLink(pLink);
    };

    if (!bPoliceSelected)
    {
        // Track one step past the stock visible range so the renderer-owned
        // padding image can be hidden explicitly beyond the right arrow.
        for (int nDirection = 0;
             nDirection < 2 && nPoliceDistance == 0u;
             ++nDirection)
        {
            const bool bNext = nDirection != 0;
            void* pProbeOption = pCurrentOption;
            for (std::uint32_t nDistance = 1u;
                 nDistance <= kMaximumTrackedPoliceDistance;
                 ++nDistance)
            {
                pProbeOption = pStepOption(pProbeOption, bNext);
                if (!GameMemory::IsReadable(
                        pProbeOption, game::layout::IconOptionSize))
                {
                    break;
                }
                if (IsPoliceCareerOption(pProbeOption))
                {
                    nPoliceDistance = nDistance;
                    bPoliceToNext = bNext;
                    break;
                }
            }
        }
    }

    if (!GameMemory::IsReadable(
            pBoundObject, game::layout::FEObjectSize))
    {
        return;
    }
    void* const pBoundState = game::Field<void*>(
        pBoundObject, game::layout::FEObjectRenderState);
    if (!GameMemory::IsReadable(
            pBoundState,
            game::layout::FERenderStateScaleY + sizeof(float)))
    {
        return;
    }

    const bool bPoliceVisible = bPoliceSelected ||
        (nPoliceDistance != 0u &&
         nPoliceDistance <= kMaximumVisiblePoliceDistance);
    if (!bPoliceVisible)
    {
        m_bPolicePresentationInitialized = true;
        m_nPolicePresentationMode = kHiddenPolicePresentationMode;
        m_nPoliceSelectionAnimationStart = 0u;
        using THideObject = void(CPA_CDECL*)(void* pObject);
        const auto pHideObject = RebasedFunction<THideObject>(
            game::address::function::FEngHideObject);
        if (IsExecutableFunction(
                reinterpret_cast<const void*>(pHideObject)))
        {
            pHideObject(pBoundObject);
        }
        return;
    }

    // Stock has three visual modes: selected, near and far.
    const std::uint32_t nStyleIndex = bPoliceSelected
        ? 0u
        : (nPoliceDistance == 1u ? 1u : 2u);
    const auto& style = kMainMenuCarouselStyles[nStyleIndex];
    float fTargetWidth = style.fSize;
    float fTargetHeight = style.fSize;
    std::uint8_t nTargetAlpha = style.nAlpha;

    const float fCurrentWidth = game::Field<float>(
        pBoundState, game::layout::FERenderStateScaleX);
    const float fCurrentHeight = game::Field<float>(
        pBoundState, game::layout::FERenderStateScaleY);
    constexpr std::size_t kRenderStateAlpha = 0x0Cu;
    const std::uint8_t nCurrentAlpha = static_cast<std::uint8_t>(
        game::Field<std::uint32_t>(
            pBoundState, kRenderStateAlpha) & 0xFFu);

    const std::uint32_t nPresentationMode = bPoliceSelected
        ? 0u
        : nPoliceDistance;
    if (!m_bPolicePresentationInitialized)
    {
        m_bPolicePresentationInitialized = true;
        m_nPolicePresentationMode = nPresentationMode;
    }
    else if (m_nPolicePresentationMode != nPresentationMode)
    {
        const bool bEnteringSelected = bPoliceSelected;
        m_nPolicePresentationMode = nPresentationMode;
        if (bEnteringSelected)
        {
            m_nPoliceSelectionAnimationStart = GetTickCount();
            m_fPoliceAnimationStartSize =
                (fCurrentWidth + fCurrentHeight) * 0.5f;
            m_nPoliceAnimationStartAlpha = nCurrentAlpha;
        }
        else
        {
            m_nPoliceSelectionAnimationStart = 0u;
        }
    }

    // The police option owns the renderer's former padding image, whose
    // original centre is slightly outside the normal option track. Mirror a
    // stock option at the same distance across the selected item to recover
    // the exact native slot centre for both visible distance modes.
    bool bHasTargetCenter = false;
    float fTargetCenterX = 0.0f;
    float fTargetCenterY = 0.0f;
    if (!bPoliceSelected)
    {
        void* pOppositeOption = pCurrentOption;
        for (std::uint32_t nStep = 0u;
             nStep < nPoliceDistance;
             ++nStep)
        {
            pOppositeOption = pStepOption(
                pOppositeOption, !bPoliceToNext);
        }
        if (GameMemory::IsReadable(
                pOppositeOption, game::layout::IconOptionSize))
        {
            void* const pCurrentObject = game::Field<void*>(
                pCurrentOption, game::layout::IconOptionBoundObject);
            void* const pOppositeObject = game::Field<void*>(
                pOppositeOption, game::layout::IconOptionBoundObject);
            if (GameMemory::IsReadable(
                    pCurrentObject, game::layout::FEObjectSize) &&
                GameMemory::IsReadable(
                    pOppositeObject, game::layout::FEObjectSize))
            {
                void* const pCurrentState = game::Field<void*>(
                    pCurrentObject, game::layout::FEObjectRenderState);
                void* const pOppositeState = game::Field<void*>(
                    pOppositeObject, game::layout::FEObjectRenderState);
                if (GameMemory::IsReadable(
                        pCurrentState,
                        game::layout::FERenderStateScaleY + sizeof(float)) &&
                    GameMemory::IsReadable(
                        pOppositeState,
                        game::layout::FERenderStateScaleY + sizeof(float)))
                {
                    // Copy the stock option's live render state rather than
                    // its stationary endpoint. Its native controller already
                    // interpolates size and alpha at the correct speed.
                    const float fAnimatedWidth = game::Field<float>(
                        pOppositeState,
                        game::layout::FERenderStateScaleX);
                    const float fAnimatedHeight = game::Field<float>(
                        pOppositeState,
                        game::layout::FERenderStateScaleY);
                    if (fAnimatedWidth > 1.0f &&
                        fAnimatedWidth < 256.0f &&
                        fAnimatedHeight > 1.0f &&
                        fAnimatedHeight < 256.0f)
                    {
                        fTargetWidth = fAnimatedWidth;
                        fTargetHeight = fAnimatedHeight;
                    }
                    nTargetAlpha = static_cast<std::uint8_t>(
                        game::Field<std::uint32_t>(
                            pOppositeState,
                            kRenderStateAlpha) & 0xFFu);
                    fTargetCenterX = 2.0f * game::Field<float>(
                        pCurrentState,
                        game::layout::FERenderStateCenterX) -
                        game::Field<float>(
                            pOppositeState,
                            game::layout::FERenderStateCenterX);
                    fTargetCenterY = 2.0f * game::Field<float>(
                        pCurrentState,
                        game::layout::FERenderStateCenterY) -
                        game::Field<float>(
                            pOppositeState,
                            game::layout::FERenderStateCenterY);
                    bHasTargetCenter = true;
                }
            }
        }
    }

    if (bPoliceSelected &&
        m_nPoliceSelectionAnimationStart != 0u)
    {
        const std::uint32_t nElapsed =
            GetTickCount() - m_nPoliceSelectionAnimationStart;
        float fProgress = static_cast<float>(nElapsed) /
            static_cast<float>(kPoliceSelectionAnimationDurationMs);
        if (fProgress >= 1.0f)
        {
            fProgress = 1.0f;
            m_nPoliceSelectionAnimationStart = 0u;
        }
        else if (fProgress < 0.0f)
        {
            fProgress = 0.0f;
        }
        const float fSmoothProgress =
            fProgress * fProgress * (3.0f - 2.0f * fProgress);
        fTargetWidth = m_fPoliceAnimationStartSize +
            (style.fSize - m_fPoliceAnimationStartSize) *
                fSmoothProgress;
        fTargetHeight = fTargetWidth;
        const float fAnimatedAlpha =
            static_cast<float>(m_nPoliceAnimationStartAlpha) +
            (static_cast<float>(style.nAlpha) -
             static_cast<float>(m_nPoliceAnimationStartAlpha)) *
                fSmoothProgress;
        nTargetAlpha = static_cast<std::uint8_t>(
            fAnimatedAlpha + 0.5f);
    }
    const std::uint32_t nTargetColor =
        (static_cast<std::uint32_t>(nTargetAlpha) << 24u) |
        0x00FFFFFFu;

    // The visual borrowed from the carousel's former right padding slot may
    // still carry that slot's hidden bit. Native selection updates run before
    // our post-refresh binding, so explicitly expose the renderer-owned image
    // while Police Career is the current option. FEngShowObject also dirties
    // the render state exactly as the stock frontend scripts do.
    using TShowObject = void(CPA_CDECL*)(void* pObject);
    const auto pShowObject = RebasedFunction<TShowObject>(
        game::address::function::FEngShowObject);
    if (IsExecutableFunction(
            reinterpret_cast<const void*>(pShowObject)))
    {
        pShowObject(pBoundObject);
    }
    using TSetObjectColor = void(CPA_CDECL*)(
        void* pObject, std::uint32_t nColor);
    const auto pSetObjectColor = RebasedFunction<TSetObjectColor>(
        game::address::function::SetUiObjectColor);
    if (IsExecutableFunction(
            reinterpret_cast<const void*>(pSetObjectColor)))
    {
        pSetObjectColor(pBoundObject, nTargetColor);
    }
    if (bHasTargetCenter)
    {
        using TSetObjectCenter = void(CPA_CDECL*)(
            void* pObject, float fCenterX, float fCenterY);
        const auto pSetObjectCenter = RebasedFunction<TSetObjectCenter>(
            game::address::function::FEngSetObjectCenter);
        if (IsExecutableFunction(
                reinterpret_cast<const void*>(pSetObjectCenter)))
        {
            pSetObjectCenter(
                pBoundObject, fTargetCenterX, fTargetCenterY);
        }
    }
    if (fTargetWidth > 1.0f && fTargetHeight > 1.0f)
    {
        if (GameMemory::IsReadable(
                pBoundState,
                game::layout::FERenderStateScaleY + sizeof(float)))
        {
            const float fWidth = game::Field<float>(
                pBoundState, game::layout::FERenderStateScaleX);
            const float fHeight = game::Field<float>(
                pBoundState, game::layout::FERenderStateScaleY);
            const float fWidthDelta = fWidth - fTargetWidth;
            const float fHeightDelta = fHeight - fTargetHeight;
            if (fWidthDelta < -0.01f || fWidthDelta > 0.01f ||
                fHeightDelta < -0.01f || fHeightDelta > 0.01f)
            {
                using TSetObjectSize = void(CPA_CDECL*)(
                    void* pObject, float fWidth, float fHeight);
                const auto pSetObjectSize =
                    RebasedFunction<TSetObjectSize>(
                        game::address::function::FEngSetObjectSize);
                if (IsExecutableFunction(
                        reinterpret_cast<const void*>(pSetObjectSize)))
                {
                    pSetObjectSize(
                        pBoundObject,
                        fTargetWidth,
                        fTargetHeight);
                }
            }
        }
    }

    if (!bPoliceSelected)
    {
        return;
    }

    void* pText = game::Field<void*>(
        pScreen,
        game::layout::IconScrollerPrimaryText);
    if (!GameMemory::IsReadable(
            pText,
            game::layout::FEObjectRenderState +
                sizeof(void*)))
    {
        return;
    }
    using TSetText = int(CPA_CDECL*)(
        const char* szPackageName, void* pText,
        const char* szFormat, ...);
    const auto pSetText = RebasedFunction<TSetText>(
        game::address::function::FEngSetFormattedText);
    if (IsExecutableFunction(
            reinterpret_cast<const void*>(pSetText)))
    {
        const char* const szPackageName =
            game::Field<const char*>(
                pScreen,
                game::layout::FrontendScreenPackageName);
        if (GameMemory::IsReadable(
                szPackageName, sizeof(kMainMenuPackage)))
        {
            pSetText(
                szPackageName, pText,
                "%s", kPoliceCareerLabel);
            if (!m_bPolicePresentationLogged)
            {
                char szLine[192]{};
                wsprintfA(
                    szLine,
                    "Police Career icon shown on FE object %p type=%u flags=%08X texture=%08X size=%ux%u",
                    pBoundObject,
                    static_cast<unsigned>(game::Field<std::uint32_t>(
                        pBoundObject, game::layout::FEObjectType)),
                    static_cast<unsigned>(game::Field<std::uint32_t>(
                        pBoundObject, game::layout::FEObjectFlags)),
                    static_cast<unsigned>(game::Field<std::uint32_t>(
                        pBoundObject, game::layout::FEObjectHandle)),
                    static_cast<unsigned>(m_fPoliceIconWidth),
                    static_cast<unsigned>(m_fPoliceIconHeight));
                Log(szLine);
                m_bPolicePresentationLogged = true;
            }
        }
    }
}

bool CPoliceCareerMenu::MovePoliceCareerInsideCarousel(
    void* pScreen, void* pOption, void* pBoundObject)
{
    if (!GameMemory::IsReadable(
            pScreen,
            game::layout::IconScrollerRightBoundaryOption +
                sizeof(void*)) ||
        !GameMemory::IsReadable(
            pOption, game::layout::IconOptionSize) ||
        !GameMemory::IsReadable(
            pBoundObject, game::layout::FEObjectSize))
    {
        return false;
    }

    void* const pRightBoundary = game::Field<void*>(
        pScreen,
        game::layout::IconScrollerRightBoundaryOption);
    if (!GameMemory::IsReadable(
            pRightBoundary, game::layout::IconOptionSize) ||
        pRightBoundary == pOption)
    {
        return false;
    }
    void* const pRightObject = game::Field<void*>(
        pRightBoundary,
        game::layout::IconOptionBoundObject);
    if (!GameMemory::IsReadable(
            pRightObject, game::layout::FEObjectSize))
    {
        return false;
    }

    // option_N at the carousel boundary is a real renderer node, but the
    // boundary script collapses its image size to zero. Find the nearest
    // sibling image with stock non-zero dimensions and use those exact
    // dimensions for the Police Career icon.
    m_fPoliceIconWidth = 0.0f;
    m_fPoliceIconHeight = 0.0f;
    void* pSizeTemplate = game::Field<void*>(
        pRightObject, game::layout::FEObjectNext);
    for (std::uint32_t nProbe = 0u;
         nProbe < 32u && GameMemory::IsReadable(
             pSizeTemplate, game::layout::FEObjectSize);
         ++nProbe)
    {
        if (pSizeTemplate == pRightObject)
        {
            break;
        }
        void* const pTemplateState = game::Field<void*>(
            pSizeTemplate, game::layout::FEObjectRenderState);
        if (game::Field<std::uint32_t>(
                pSizeTemplate, game::layout::FEObjectType) == 1u &&
            GameMemory::IsReadable(
                pTemplateState,
                game::layout::FERenderStateScaleY + sizeof(float)))
        {
            const float fWidth = game::Field<float>(
                pTemplateState, game::layout::FERenderStateScaleX);
            const float fHeight = game::Field<float>(
                pTemplateState, game::layout::FERenderStateScaleY);
            if (fWidth > 1.0f && fWidth < 256.0f &&
                fHeight > 1.0f && fHeight < 256.0f)
            {
                m_fPoliceIconWidth = fWidth;
                m_fPoliceIconHeight = fHeight;
                break;
            }
        }
        void* const pNext = game::Field<void*>(
            pSizeTemplate, game::layout::FEObjectNext);
        if (pNext == pSizeTemplate)
        {
            break;
        }
        pSizeTemplate = pNext;
    }
    auto* const pPoliceLink = reinterpret_cast<std::uint8_t*>(
        pOption) + game::layout::IconOptionNextLink;
    auto* const pRightLink = reinterpret_cast<std::uint8_t*>(
        pRightBoundary) + game::layout::IconOptionNextLink;
    void* const pBeforeRightLink = game::Field<void*>(
        pRightBoundary,
        game::layout::IconOptionPreviousLink);
    void* const pAfterPoliceLink = game::Field<void*>(
        pOption,
        game::layout::IconOptionNextLink);
    if (!GameMemory::IsReadable(
            pBeforeRightLink, 2u * sizeof(void*)) ||
        !GameMemory::IsReadable(
            pAfterPoliceLink, 2u * sizeof(void*)) ||
        game::Field<void*>(
            pRightBoundary,
            game::layout::IconOptionNextLink) !=
            pPoliceLink ||
        game::Field<void*>(
            pOption,
            game::layout::IconOptionPreviousLink) !=
            pRightLink)
    {
        return false;
    }

    // AddOption appends after the right padding option because the previous
    // factory has already finalized the carousel. Move the new link before
    // that padding node while preserving the circular intrusive list.
    game::Field<void*>(pBeforeRightLink, 0u) = pPoliceLink;
    game::Field<void*>(
        pOption,
        game::layout::IconOptionPreviousLink) =
        pBeforeRightLink;
    game::Field<void*>(
        pOption,
        game::layout::IconOptionNextLink) =
        pRightLink;
    game::Field<void*>(
        pRightBoundary,
        game::layout::IconOptionPreviousLink) =
        pPoliceLink;
    game::Field<void*>(
        pRightBoundary,
        game::layout::IconOptionNextLink) =
        pAfterPoliceLink;
    game::Field<void*>(pAfterPoliceLink, sizeof(void*)) =
        pRightLink;

    const float fPolicePosition = game::Field<float>(
        pOption,
        game::layout::IconOptionCarouselPosition);
    game::Field<float>(
        pOption,
        game::layout::IconOptionCarouselPosition) =
        game::Field<float>(
            pRightBoundary,
            game::layout::IconOptionCarouselPosition);
    game::Field<float>(
        pRightBoundary,
        game::layout::IconOptionCarouselPosition) =
        fPolicePosition;

    // FEObject::Clone performed after MainMenu.fng Startup creates an object
    // which is searchable and bindable but is not present in the package's
    // already-built render graph.  Keep that invisible clone as the new
    // right-padding visual and give Police Career the original padding image,
    // which is guaranteed to be registered with the renderer.  Both images
    // came from the same option_N template, so their captured geometry is
    // equivalent; the native controller continues to own all positioning.
    game::Field<void*>(
        pOption,
        game::layout::IconOptionBoundObject) =
        pRightObject;
    game::Field<void*>(
        pRightBoundary,
        game::layout::IconOptionBoundObject) =
        pBoundObject;

    using TSetTexture = void(CPA_CDECL*)(
        void* pObject, std::uint32_t nTextureHash);
    const auto pSetTexture = RebasedFunction<TSetTexture>(
        game::address::function::FEngSetObjectTexture);
    if (!IsExecutableFunction(
            reinterpret_cast<const void*>(pSetTexture)))
    {
        return false;
    }
    pSetTexture(pRightObject, kPoliceCareerIconHash);
    using TSetObjectSize = void(CPA_CDECL*)(
        void* pObject, float fWidth, float fHeight);
    const auto pSetObjectSize = RebasedFunction<TSetObjectSize>(
        game::address::function::FEngSetObjectSize);
    if (m_fPoliceIconWidth > 1.0f &&
        m_fPoliceIconHeight > 1.0f &&
        IsExecutableFunction(
            reinterpret_cast<const void*>(pSetObjectSize)))
    {
        pSetObjectSize(
            pRightObject,
            m_fPoliceIconWidth,
            m_fPoliceIconHeight);
    }
    pSetTexture(
        pBoundObject,
        game::Field<std::uint32_t>(
            pRightBoundary,
            game::layout::IconOptionIconHash));

    char szLine[160]{};
    wsprintfA(
        szLine,
        "Police Career option inserted using renderer-owned image size %ux%u",
        static_cast<unsigned>(m_fPoliceIconWidth),
        static_cast<unsigned>(m_fPoliceIconHeight));
    Log(szLine);
    return true;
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
