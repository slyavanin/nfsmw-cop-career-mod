#include "ui/feng/fe_text.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <cmath>

namespace cpa::nfs
{
CFEText::CFEText(native::FEText* pNativeText) :
    m_pNativeText(pNativeText)
{
}

bool CFEText::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeText, mw05::layout::FEObjectRenderState + sizeof(void*)) && mw05::GetField<int>(
               m_pNativeText,
               mw05::layout::FEObjectType
           ) == mw05::layout::FEObjectTypeText;
}

native::FEText* CFEText::GetNativeObject() const
{
    return IsValid() ? m_pNativeText : nullptr;
}

bool CFEText::IsVisible() const
{
    return IsValid() && (mw05::GetField<std::uint32_t>(m_pNativeText, mw05::layout::FEObjectFlags) &
                         mw05::layout::FEObjectHidden) == 0;
}

bool CFEText::GetCenter(float& fX, float& fY) const
{
    if (!IsValid())
    {
        return false;
    }
    void* pRenderState = mw05::GetField<void*>(m_pNativeText, mw05::layout::FEObjectRenderState);
    if (!GameMemory::IsReadable(pRenderState, mw05::layout::FERenderStateCenterY + sizeof(float)))
    {
        return false;
    }
    const float x = mw05::GetField<float>(pRenderState, mw05::layout::FERenderStateCenterX);
    const float y = mw05::GetField<float>(pRenderState, mw05::layout::FERenderStateCenterY);
    if (!std::isfinite(x) || !std::isfinite(y))
    {
        return false;
    }
    fX = x;
    fY = y;
    return true;
}

bool CFEText::SetCenter(float fX, float fY) const
{
    if (!IsValid() || !std::isfinite(fX) || !std::isfinite(fY))
    {
        return false;
    }
    using TSetCenter = void(NFSMOD_CDECL*)(void*, float, float);
    const auto setCenter = reinterpret_cast<TSetCenter>(GameMemory::Rebase(
        mw05::address::function::FEngSetObjectCenter
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(setCenter)))
    {
        return false;
    }
    setCenter(m_pNativeText, fX, fY);
    return true;
}

bool CFEText::SetNamedText(const char* package, std::uint32_t hash, const char* text)
{
    using Set = int(NFSMOD_CDECL*)(const char*, std::uint32_t, const char*, ...);
    const auto call = GameMemory::GetRebasedFunction<Set>(mw05::address::function::FEngSetNamedFormattedText);
    if (!package || !text || !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(call)))
    {
        return false;
    }
    return call(package, hash, "%s", text) == 0;
}

bool CFEText::SetText(const char* szText) const
{
    if (!IsValid() || !szText)
    {
        return false;
    }
    using TSetText = int(NFSMOD_CDECL*)(const char*, void*, const char*, ...);
    const auto setText = reinterpret_cast<TSetText>(GameMemory::Rebase(mw05::address::function::FEngSetFormattedText));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(setText)))
    {
        return false;
    }
    // The package argument is used only for groups; IsValid() requires a text object.
    return setText(nullptr, m_pNativeText, "%s", szText) == 0;
}

bool CFEText::SetVisible(bool bVisible) const
{
    if (!IsValid())
    {
        return false;
    }
    using TSetVisible = void(NFSMOD_CDECL*)(void*);
    const auto setVisible = reinterpret_cast<TSetVisible>(GameMemory::Rebase(
        bVisible ? mw05::address::function::FEngShowObject : mw05::address::function::FEngHideObject
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(setVisible)))
    {
        return false;
    }
    setVisible(m_pNativeText);
    return true;
}
} // namespace cpa::nfs
