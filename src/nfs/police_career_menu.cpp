#include "nfs/police_career_menu.hpp"

#include <windows.h>

#include <cstdint>

#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{
namespace
{

constexpr char kMainMenuSubPackage[] = "MainMenu_Sub.fng";
// Direct frontend text uses Russian.bin's game-specific character map.
constexpr char kPoliceCareerLabel[] =
    "\x9A\x81\x8A\x83\xB0\x83\x96"; // "Полиция"
constexpr std::uint32_t kPoliceCareerIconHash = 0x508D9F58u;
constexpr std::uint32_t kCareerLanguageHash = 0x5815A2B5u;
constexpr std::uint32_t kStockCareerIconHash = 0x03704F3Du;

template <typename TFunction>
TFunction RebasedFunction(std::uintptr_t nPreferredAddress)
{
    return reinterpret_cast<TFunction>(
        GameMemory::Rebase(nPreferredAddress));
}

} // namespace

bool CPoliceCareerMenu::Register(
    CMainMenuFramework& framework,
    TLog pLog)
{
    if (IsRegistered())
    {
        return m_pFramework == &framework;
    }
    m_pFramework = &framework;
    m_pLog = pLog;
    CMainMenuFramework::SItemDescriptor descriptor{};
    descriptor.szId = "police_career";
    descriptor.nIconHash = kPoliceCareerIconHash;
    descriptor.nLanguageHash = kCareerLanguageHash;
    descriptor.nInsertAfterIconHash = kStockCareerIconHash;
    descriptor.szSelectedLabel = kPoliceCareerLabel;
    descriptor.pContext = this;
    descriptor.pActivate = &Activate;
    descriptor.pNotify = &Notify;
    if (!framework.RegisterItem(descriptor, &m_nItem))
    {
        m_pFramework = nullptr;
        m_nItem = CMainMenuFramework::InvalidItem;
        Log("Police Career could not register its MainMenu item");
        return false;
    }
    Log("Police Career registered with the MainMenu framework");
    return true;
}

void CPoliceCareerMenu::OnIconResourceReady()
{
    if (m_pFramework)
    {
        m_pFramework->OnTextureResourceReady(
            kPoliceCareerIconHash);
    }
}

bool CPoliceCareerMenu::Activate(
    void* pContext,
    const CMainMenuFramework::SAction& action)
{
    return pContext
        ? static_cast<CPoliceCareerMenu*>(pContext)->
              OnActivate(action)
        : false;
}

void CPoliceCareerMenu::Notify(
    void* pContext,
    const CMainMenuFramework::SNotification& notification)
{
    if (pContext)
    {
        static_cast<CPoliceCareerMenu*>(pContext)->
            OnNotify(notification);
    }
}

bool CPoliceCareerMenu::OnActivate(
    const CMainMenuFramework::SAction& action)
{
    // PAD_ACCEPT and the resulting option BUTTON_PRESSED can both reach the
    // framework. One pending route is enough; this keeps activation idempotent.
    if (m_bCareerSwitchPending)
    {
        return true;
    }
    using TStockCareerReact = void(CPA_THISCALL*)(
        void* pOption, const char* szPackageName,
        std::uint32_t nMessage, void* pObject,
        std::uint32_t nParam1, std::uint32_t nParam2);
    const auto pStockCareerReact =
        RebasedFunction<TStockCareerReact>(
            game::address::function::UIMainCareerOptionReact);
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(pStockCareerReact)))
    {
        m_bPoliceCareerIntent = false;
        Log("Police Career transition failed: stock Career handler unavailable");
        return false;
    }
    pStockCareerReact(
        action.pOption, action.szPackageName,
        game::feng_message::ButtonPressed,
        action.pObject, action.nParam1, action.nParam2);
    m_bPoliceCareerIntent = true;
    m_bCareerSwitchPending = true;
    Log("Police Career selected through the MainMenu framework");
    return true;
}

void CPoliceCareerMenu::OnNotify(
    const CMainMenuFramework::SNotification& notification)
{
    const bool bAccept =
        notification.nMessage == game::feng_message::PadAccept ||
        notification.nMessage == game::feng_message::ButtonPressed;
    if (notification.ePhase ==
            CMainMenuFramework::ENotifyPhase::BeforeNative)
    {
        if ((bAccept && !notification.bThisItemSelected) ||
            notification.nMessage == game::feng_message::PadBack)
        {
            m_bPoliceCareerIntent = false;
            m_bCareerSwitchPending = false;
        }
        return;
    }
    if (m_bCareerSwitchPending)
    {
        m_bCareerSwitchPending = false;
        SwitchToCareerSubMenu();
    }
}

bool CPoliceCareerMenu::SwitchToCareerSubMenu()
{
    auto** const pManager = reinterpret_cast<void**>(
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
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(pSwitchScreen)))
    {
        Log("Police Career transition failed: screen switch unavailable");
        return false;
    }
    pSwitchScreen(
        *pManager, kMainMenuSubPackage,
        0u, 0u, false);
    Log("Police Career switched to the stock Career submenu");
    return true;
}

void CPoliceCareerMenu::Log(const char* szMessage) const
{
    if (m_pLog && szMessage)
    {
        m_pLog(szMessage);
    }
}

} // namespace cpa::nfs
