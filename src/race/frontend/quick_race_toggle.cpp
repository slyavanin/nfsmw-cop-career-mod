#include "race/frontend/quick_race_toggle.hpp"
#include "platform/mw05/quick_race_options.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "frontend/fe_text.hpp"

namespace cpa::nfs
{
namespace qr = mw05::quick_race_options;

namespace
{
template <class T>
T Native(std::uintptr_t address)
{
    return reinterpret_cast<T>(GameMemory::Rebase(address));
}

void SetLiteral(void* node, const char* text)
{
    const CFEText label(static_cast<native::FEText*>(node));
    if (label.IsValid() && text)
    {
        Native<void(CPA_CDECL*)(void*, std::uint32_t)>(qr::SetTextLanguageHash)(node, 0u);
        label.SetText(text);
    }
}
} // namespace
QuickRaceToggleView QuickRaceToggleView::Create(std::uintptr_t* table)
{
    void* option = Native<void*(CPA_CDECL*)(std::size_t)>(qr::Allocate)(qr::ToggleSize);
    if (option)
    {
        Native<void*(CPA_THISCALL*)(void*, bool)>(qr::ConstructToggle)(option, true);
        *static_cast<std::uintptr_t**>(option) = table;
    }
    return QuickRaceToggleView(option);
}

bool QuickRaceToggleView::IsValid() const
{
    return GameMemory::IsReadable(m_object, qr::ToggleSize);
}

void QuickRaceToggleView::AddToScreen(void* screen) const
{
    // Native AddToggle creates labels/arrows, links the row, then calls Refresh.
    Native<int(CPA_THISCALL*)(void*, void*, int)>(qr::AddToggle)(screen, m_object, 1);
}

void QuickRaceToggleView::MarkChanged() const
{
    game::Field<std::uint8_t>(m_object, qr::Changed) = 1u;
}

void QuickRaceToggleView::SetText(const char* label, const char* value) const
{
    SetLiteral(game::Field<void*>(m_object, qr::Label), label);
    SetLiteral(game::Field<void*>(m_object, qr::Value), value);
}
} // namespace cpa::nfs
