#include "ui/controls/quick_race_toggle.hpp"
#include <NFSMODSDK/Game.MW05/Abi/QuickRaceOptions.h>
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include "ui/feng/fe_text.hpp"

namespace cpa::nfs
{
namespace qr = mw05::abi::quick_race_options;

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
        ResolveNativeAddress<void(NFSMOD_CDECL*)(void*, std::uint32_t)>(qr::SetTextLanguageHash)(node, 0u);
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
    mw05::GetField<std::uint8_t>(m_object, qr::Changed) = 1u;
}

void QuickRaceToggleView::SetText(const char* label, const char* value) const
{
    SetLiteral(mw05::GetField<void*>(m_object, qr::Label), label);
    SetLiteral(mw05::GetField<void*>(m_object, qr::Value), value);
}
} // namespace cpa::nfs
