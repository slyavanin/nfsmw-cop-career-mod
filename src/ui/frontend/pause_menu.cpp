#include "ui/frontend/pause_menu.hpp"
#include "platform/logger.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/IconScroller.h>
#include <NFSMODSDK/Game.MW05/Frontend/FrontendScreen.h>
#include <NFSMODSDK/Game.MW05/Frontend/FEngManager.h>
#include "game/game.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Frontend/PauseMenuAbi.h>

#include <array>
#include <cstdio>
#include <cstring>

namespace cpa::nfs
{
namespace
{
using Profile = mw05::abi::PauseMenu;
using Screen = native::IconScroller;
using Notify = void(NFSMOD_THISCALL*)(Screen*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
using Refresh = void(NFSMOD_THISCALL*)(Screen*);
FunctionDetour buildHook;
std::array<void*, mw05::slot::FrontendScreenVirtualCount> screenTable{};
std::array<void*, mw05::slot::IconOptionVirtualCount> optionTable{};
Notify originalNotify = nullptr;
Refresh originalRefresh = nullptr;
constexpr char Package[] = "Pause_Main.fng";

bool IsSelected(Screen* screen)
{
    const auto option = IconScroller(screen).GetCurrentOption();
    return option.IsValid() && *reinterpret_cast<void***>(option.GetNativeObject()) == optionTable.data();
}

void Present(Screen* screen)
{
    if (!IsSelected(screen))
    {
        return;
    }
    char text[128]{};
    const auto& language = *g_pGame->pUI->pLanguage;
    const char* label = "Leave pursuit";
    if (language.IsLanguage(mw05::frontend_language::Russian) && language.EncodeText(
            L"Выйти из погони",
            text,
            sizeof(text)
        ))
    {
        label = text;
    }
    IconScroller(screen).GetPrimaryText().SetText(label);
}

void NFSMOD_FASTCALL RefreshPause(Screen* screen, void*)
{
    originalRefresh(screen);
    Present(screen);
}

void NFSMOD_FASTCALL NotifyPause(
    Screen* screen,
    void*,
    std::uint32_t message,
    void* object,
    std::uint32_t param1,
    std::uint32_t param2
)
{
    if (IsSelected(screen) && (message == mw05::feng_message::PadAccept || message == mw05::feng_message::ButtonPressed))
    {
        const IconScroller view(screen);
        if (view.IsAcceptEnabled() && view.GetCurrentOption().CanActivate() && g_pGame->pPursuit->RequestLeavePursuit())
        {
            // Use the native Back/resume animation and unpause message. Never
            // forward this option's Accept to the stock quit-game action.
            originalNotify(screen, mw05::feng_message::PadBack, nullptr, 0u, 0u);
        }
        return;
    }
    originalNotify(screen, message, object, param1, param2);
    // ExitComplete can destroy the screen. RefreshPause owns label updates.
}

std::uint32_t NFSMOD_FASTCALL ReactLeave(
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
    if (!GameMemory::IsReadable(screen, mw05::layout::IconScrollerNextOptionIndex + sizeof(unsigned)))
    {
        return;
    }
    const auto name = FrontendScreen(reinterpret_cast<native::FrontendScreen*>(screen)).GetPackageName();
    if (!GameMemory::IsReadable(name, sizeof(Package)) || std::strcmp(name, Package))
    {
        return;
    }
    auto** nativeTable = reinterpret_cast<void**>(GameMemory::Rebase(Profile::ScreenVTable));
    if (*reinterpret_cast<void***>(screen) != nativeTable)
    {
        return;
    }

    const auto package = FEngManager::Get().FindPackage(Package);
    if (!package.IsValid())
    {
        return;
    }
    const auto index = mw05::GetField<unsigned>(screen, mw05::layout::IconScrollerNextOptionIndex);
    if (index < 1u || index > 32u)
    {
        return;
    }
    using Hash = std::uint32_t(NFSMOD_CDECL*)(const char*);
    const auto hash = GameMemory::GetRebasedFunction<Hash>(mw05::address::function::FEHashUpper);
    char nameBuffer[32]{};
    std::snprintf(nameBuffer, sizeof(nameBuffer), "option_%u", index);
    const auto targetHash = hash(nameBuffer);
    if (!package.FindObject(targetHash).IsValid())
    {
        FEObject source(nullptr);
        for (unsigned previous = index; previous > 1u && !source.IsValid();)
        {
            std::snprintf(nameBuffer, sizeof(nameBuffer), "option_%u", --previous);
            source = package.FindObject(hash(nameBuffer));
        }
        if (!source.IsValid() || !package.CloneObjectAfter(source, targetHash))
        {
            return;
        }
    }
    const auto option = g_pGame->pUI->pControls->CreateMenuIconOption(Profile::ExitIcon, Profile::ExitLabel, 0u);
    if (!option.IsValid())
    {
        return;
    }
    *reinterpret_cast<void***>(option.GetNativeObject()) = optionTable.data();
    const auto bound = IconScroller(screen).AddOption(option);
    if (!bound.IsValid())
    {
        return; // AddOption already owns the option.
    }
    bound.SetTexture(Profile::ExitIcon);
    *reinterpret_cast<void***>(screen) = screenTable.data();
    NFSLog("police pause menu: leave-pursuit option inserted first");
}

void NFSMOD_FASTCALL BuildPause(Screen* screen, void*)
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
    const auto destructor = GameMemory::Rebase(mw05::address::function::DestroyMainMenuIconOption);
    if (!GameMemory::MatchesCode(mw05::address::function::DestroyMainMenuIconOption, Profile::DestroyIconOptionSignature))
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
