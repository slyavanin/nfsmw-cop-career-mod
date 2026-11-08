#include "platform/sdk.hpp"
#include "ui/controls/menu_controls.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/MenuFunctionsAbi.h>
#include <NFSMODSDK/Game.MW05/Frontend/QuickRaceToggle.h>

namespace cpa::runtime
{
namespace qr = mw05::abi::quick_race_options;
namespace menu = mw05::abi::menu_functions;

bool CMenuControls::InitializeMenuToggles()
{
    if (m_menuTogglesReady) return true;
    const auto* table = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(qr::TrafficToggleVtable));
    constexpr auto& expected = qr::ExpectedTrafficToggleVtable;
    if (!GameMemory::IsReadable(table, sizeof(expected))) return false;
    // Preserve every native slot, including the game's deleting destructor.
    for (std::size_t i = 0; i < m_menuToggleVtable.size(); ++i)
    {
        if (table[i] != GameMemory::Rebase(expected[i]) ||
            !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(table[i]))) return false;
        m_menuToggleVtable[i] = table[i];
    }
    using Profile = mw05::abi::QuickRaceOptions;
    if (!GameMemory::MatchesCode(qr::ConstructToggle, Profile::ConstructToggleSignature) ||
        !GameMemory::MatchesCode(qr::AddToggle, Profile::AddToggleSignature) ||
        !GameMemory::MatchesCode(qr::SetTextLanguageHash, Profile::SetTextLanguageHashSignature) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(menu::AllocateQuickRaceToggle.Get())))
        return false;
    m_menuToggleVtable[qr::ReactSlot] = reinterpret_cast<std::uintptr_t>(&OnMenuToggleReact);
    m_menuToggleVtable[qr::RefreshSlot] = reinterpret_cast<std::uintptr_t>(&OnMenuToggleRefresh);
    m_menuTogglesReady = true;
    return true;
}

bool CMenuControls::AddMenuToggle(void* screen, const MenuToggle& toggle)
{
    if (!screen || toggle.id.empty() || toggle.label.empty() || !toggle.getValue || !toggle.onChanged ||
        !InitializeMenuToggles()) return false;

    MenuToggleBinding* binding = nullptr;
    for (auto& entry : m_menuToggles)
    {
        if (entry.descriptor.id == toggle.id)
        {
            binding = &entry;
            break;
        }
    }
    if (!binding)
    {
        m_menuToggles.push_back({toggle, m_menuToggleVtable});
        binding = &m_menuToggles.back();
    }
    else
    {
        binding->descriptor = toggle;
    }
    void* option = menu::AllocateQuickRaceToggle(qr::ToggleSize);
    if (!option) return false;
    menu::ConstructQuickRaceToggle(option, true);
    *static_cast<std::uintptr_t**>(option) = binding->vtable.data();
    if (!nfs::QuickRaceToggle(option).IsValid()) return false;
    // Register the binding before AddToggle: it synchronously invokes Refresh.
    menu::AddQuickRaceToggle(screen, option, 1);
    return true;
}

CMenuControls::MenuToggleBinding* CMenuControls::FindMenuToggle(void* option)
{
    if (!nfs::QuickRaceToggle(option).IsValid()) return nullptr;
    const auto* table = *static_cast<std::uintptr_t**>(option);
    for (auto& binding : m_menuToggles)
        if (binding.vtable.data() == table) return &binding;
    return nullptr;
}

void NFSMOD_FASTCALL CMenuControls::OnMenuToggleReact(void* option, void*, const char*, std::uint32_t message)
{
    auto* binding = g_pGame->pUI->pControls->FindMenuToggle(option);
    if (!binding || (message != qr::Left && message != qr::Right)) return;
    const auto& toggle = binding->descriptor;
    if (toggle.canChange && !toggle.canChange()) return;
    toggle.onChanged(!toggle.getValue());
    nfs::QuickRaceToggle(option).MarkChanged();
    OnMenuToggleRefresh(option, nullptr);
}

void NFSMOD_FASTCALL CMenuControls::OnMenuToggleRefresh(void* option, void*)
{
    auto* binding = g_pGame->pUI->pControls->FindMenuToggle(option);
    if (!binding) return;
    const auto& toggle = binding->descriptor;
    const bool enabled = toggle.getValue();
    const char* label = toggle.label.c_str();
    const char* value = enabled ? toggle.trueLabel.c_str() : toggle.falseLabel.c_str();
    char labelBuffer[96]{};
    char valueBuffer[96]{};
    const auto& language = *g_pGame->pUI->pLanguage;
    if (language.IsLanguage(mw05::frontend_language::Russian))
    {
        if (!toggle.russianLabel.empty() &&
            language.EncodeText(toggle.russianLabel.c_str(), labelBuffer, sizeof(labelBuffer))) label = labelBuffer;
        const auto& translatedValue = enabled ? toggle.russianTrueLabel : toggle.russianFalseLabel;
        if (!translatedValue.empty() &&
            language.EncodeText(translatedValue.c_str(), valueBuffer, sizeof(valueBuffer))) value = valueBuffer;
    }
    nfs::QuickRaceToggle(option).SetText(label, value);
}
} // namespace cpa::runtime
