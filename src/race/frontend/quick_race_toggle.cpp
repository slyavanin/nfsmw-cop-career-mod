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
T ResolveNativeAddress(std::uintptr_t address)
{
    return reinterpret_cast<T>(GameMemory::Rebase(address));
}

void SetLiteral(void* node, const char* text)
{
    const CFEText label(static_cast<native::FEText*>(node));
    if (label.IsValid() && text)
    {
        ResolveNativeAddress<void(CPA_CDECL*)(void*, std::uint32_t)>(qr::SetTextLanguageHash)(node, 0u);
        label.SetText(text);
    }
}
} // namespace

bool QuickRaceToggleView::IsValid() const
{
    return GameMemory::IsReadable(m_object, qr::ToggleSize);
}

void QuickRaceToggleView::MarkChanged() const
{
    game::GetField<std::uint8_t>(m_object, qr::Changed) = 1u;
}

void QuickRaceToggleView::SetText(const char* label, const char* value) const
{
    SetLiteral(game::GetField<void*>(m_object, qr::Label), label);
    SetLiteral(game::GetField<void*>(m_object, qr::Value), value);
}
} // namespace cpa::nfs
