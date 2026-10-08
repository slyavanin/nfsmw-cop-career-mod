#include "frontend/pause_menu.hpp"
#include "frontend/icon_scroller.hpp"
#include "frontend/frontend_screen.hpp"
#include "frontend/feng_manager.hpp"
#include "game/game.hpp"
#include "platform/function_detour.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/pause_menu.hpp"

#include <array>
#include <cstdio>
#include <cstring>

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::PauseMenu;
using Screen = native::IconScroller;
using Notify = void(CPA_THISCALL*)(Screen*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
using Refresh = void(CPA_THISCALL*)(Screen*);
FunctionDetour buildHook;
std::array<void*, game::slot::FrontendScreenVirtualCount> screenTable{};
std::array<void*, game::slot::IconOptionVirtualCount> optionTable{};
Notify originalNotify = nullptr;
Refresh originalRefresh = nullptr;
constexpr char Package[] = "Pause_Main.fng";

bool IsSelected(Screen* screen)
{
    const auto option = IconScrollerView(screen).GetCurrentOption();
    return option.IsValid() && *reinterpret_cast<void***>(option.GetNativeObject()) == optionTable.data();
}

void Present(Screen* screen)
{
    if (!IsSelected(screen))
    {
        return;
    }
    char text[128]{};
    const auto& language = *g_pGame->pFrontend->pLanguage;
    const char* label = "Leave pursuit";
    if (language.IsLanguage(game::frontend_language::Russian) && language.EncodeText(
            L"Выйти из погони",
            text,
            sizeof(text)
        ))
    {
        label = text;
    }
    IconScrollerView(screen).GetPrimaryText().SetText(label);
}

void CPA_FASTCALL RefreshPause(Screen* screen, void*)
{
    originalRefresh(screen);
    Present(screen);
}

void CPA_FASTCALL NotifyPause(
    Screen* screen,
    void*,
    std::uint32_t message,
    void* object,
    std::uint32_t param1,
    std::uint32_t param2
)
{
    if (IsSelected(screen) && (message == game::feng_message::PadAccept || message == game::feng_message::ButtonPressed))
    {
        const IconScrollerView view(screen);
        if (view.IsAcceptEnabled() && view.GetCurrentOption().CanActivate() && g_pGame->pPursuit->RequestLeavePursuit())
        {
            // Use the native Back/resume animation and unpause message. Never
            // forward this option's Accept to the stock quit-game action.
            originalNotify(screen, game::feng_message::PadBack, nullptr, 0u, 0u);
        }
        return;
    }
    originalNotify(screen, message, object, param1, param2);
    // ExitComplete can destroy the screen. RefreshPause owns label updates.
}

std::uint32_t CPA_FASTCALL ReactLeave(
    native::IconOption*,
    void*,
    const char*,
    std::uint32_t,
    void*,
    std::uint32_t,
    std::uint32_t
)
{
    return 0u; // Activation is consumed by the screen, including mouse input.
}

void AddLeaveOption(Screen* screen)
{
    if (!g_pGame->pPursuit->CanLeavePursuit())
    {
        return;
    }
    if (!GameMemory::IsReadable(screen, game::layout::IconScrollerNextOptionIndex + sizeof(unsigned)))
    {
        return;
    }
    const auto name = FrontendScreenView(reinterpret_cast<native::FrontendScreen*>(screen)).GetPackageName();
    if (!GameMemory::IsReadable(name, sizeof(Package)) || std::strcmp(name, Package))
    {
        return;
    }
    auto** nativeTable = reinterpret_cast<void**>(GameMemory::Rebase(Profile::ScreenVTable));
    if (*reinterpret_cast<void***>(screen) != nativeTable)
    {
        return;
    }

    const auto package = FEngManagerView::Get().FindPackage(Package);
    if (!package.IsValid())
    {
        return;
    }
    const auto index = game::GetField<unsigned>(screen, game::layout::IconScrollerNextOptionIndex);
    if (index < 1u || index > 32u)
    {
        return;
    }
    using Hash = std::uint32_t(CPA_CDECL*)(const char*);
    const auto hash = GameMemory::GetRebasedFunction<Hash>(game::address::function::FEHashUpper);
    char nameBuffer[32]{};
    std::snprintf(nameBuffer, sizeof(nameBuffer), "option_%u", index);
    const auto targetHash = hash(nameBuffer);
    if (!package.FindObject(targetHash).IsValid())
    {
        FEObjectView source(nullptr);
        for (unsigned previous = index; previous > 1u && !source.IsValid();)
        {
            std::snprintf(nameBuffer, sizeof(nameBuffer), "option_%u", --previous);
            source = package.FindObject(hash(nameBuffer));
        }
        if (!source.IsValid() || !g_pGame->pHUD->CloneMenuObjectAfter(package, source, targetHash))
        {
            return;
        }
    }
    const auto option = g_pGame->pHUD->CreateMenuIconOption(Profile::ExitIcon, Profile::ExitLabel, 0u);
    if (!option.IsValid())
    {
        return;
    }
    *reinterpret_cast<void***>(option.GetNativeObject()) = optionTable.data();
    const auto bound = IconScrollerView(screen).AddOption(option);
    if (!bound.IsValid())
    {
        return; // AddOption already owns the option.
    }
    bound.SetTexture(Profile::ExitIcon);
    *reinterpret_cast<void***>(screen) = screenTable.data();
    g_pGame->pPlatform->LogMessage("police pause menu: leave-pursuit option inserted first");
}

void CPA_FASTCALL BuildPause(Screen* screen, void*)
{
    // Insert before the stock builder assigns option_N objects and carousel
    // coordinates. Reordering links afterwards can mismatch icons and actions.
    AddLeaveOption(screen);
    reinterpret_cast<Refresh>(buildHook.trampoline)(screen);
}
}

bool InstallPolicePauseMenu()
{
    if (buildHook.address)
    {
        return true;
    }
    // The base IconOption destructor does not free storage. Use the same
    // deleting destructor as the existing custom MainMenu options.
    const auto destructor = GameMemory::Rebase(game::address::function::DestroyMainMenuIconOption);
    static constexpr std::uint8_t destructorSignature[] = {0x56, 0x8B, 0xF1, 0xE8, 0x18, 0, 0, 0};
    if (!GameMemory::MatchesCode(game::address::function::DestroyMainMenuIconOption, destructorSignature))
    {
        return false;
    }
    optionTable[0] = reinterpret_cast<void*>(destructor);
    optionTable[1] = reinterpret_cast<void*>(&ReactLeave);
    auto** table = reinterpret_cast<void**>(GameMemory::Rebase(Profile::ScreenVTable));
    if (!GameMemory::IsReadable(table, sizeof(screenTable)))
    {
        return false;
    }
    for (unsigned i = 0; i < screenTable.size(); ++i)
    {
        if (!GameMemory::IsExecutableAddress(table[i]))
        {
            return false;
        }
        screenTable[i] = table[i];
    }
    originalNotify = reinterpret_cast<Notify>(screenTable[1]);
    originalRefresh = reinterpret_cast<Refresh>(screenTable[3]);
    screenTable[1] = reinterpret_cast<void*>(&NotifyPause);
    screenTable[3] = reinterpret_cast<void*>(&RefreshPause);
    return buildHook.Attach(
        Profile::BuildOptions,
        reinterpret_cast<void*>(&BuildPause),
        Profile::BuildSignature,
        sizeof(Profile::BuildSignature)
    );
}
}
