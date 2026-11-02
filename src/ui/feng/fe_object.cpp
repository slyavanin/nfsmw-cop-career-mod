#include "ui/feng/fe_object.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <cmath>

namespace cpa::nfs
{
bool FEObjectView::IsValid() const
{
    return GameMemory::IsReadable(m_object, mw05::layout::FEObjectSize);
}

FEObjectView FEObjectView::Clone(bool copyChildren) const
{
    using Clone = native::FEObject*(NFSMOD_THISCALL*)(native::FEObject*, bool);
    const auto clone = IsValid()
                           ? GameMemory::GetExecutableVirtualFunction<Clone>(m_object, mw05::slot::FEObjectClone)
                           : nullptr;
    return FEObjectView(clone ? clone(m_object, copyChildren) : nullptr);
}

void FEObjectView::SetNameHash(std::uint32_t hash) const
{
    if (IsValid())
    {
        mw05::GetField<std::uint32_t>(m_object, mw05::layout::FEObjectNameHash) = hash;
    }
}

void FEObjectView::ClearCachedObject() const
{
    if (IsValid())
    {
        mw05::GetField<void*>(m_object, mw05::layout::FEObjectCached) = nullptr;
    }
}

bool FEObjectView::SetVisible(bool visible) const
{
    using Set = void(NFSMOD_CDECL*)(void*);
    const auto set = GameMemory::GetRebasedFunction<Set>(
        visible ? mw05::address::function::FEngShowObject : mw05::address::function::FEngHideObject
    );
    if (!GameMemory::IsReadable(m_object) || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(set)))
    {
        return false;
    }
    set(m_object);
    return true;
}

bool FEObjectView::SetTexture(std::uint32_t hash) const
{
    using Set = void(NFSMOD_CDECL*)(void*, std::uint32_t);
    const auto call = GameMemory::GetRebasedFunction<Set>(mw05::address::function::FEngSetObjectTexture);
    if (!IsValid() || !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(call)))
    {
        return false;
    }
    call(m_object, hash);
    return true;
}

bool FEObjectView::SetColor(std::uint32_t color) const
{
    void* object = m_object;
    using SetColor = void(NFSMOD_CDECL*)(void*, std::uint32_t);
    const auto setColor = reinterpret_cast<SetColor>(GameMemory::Rebase(mw05::address::function::SetUiObjectColor));
    if (!GameMemory::IsReadable(object, sizeof(void*)) || !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(setColor)
        ))
    {
        return false;
    }
    setColor(object, color);
    return true;
}

bool FEObjectView::GetTransform(float& x, float& y, float& scaleX, float& scaleY) const
{
    void* object = m_object;
    if (!GameMemory::IsReadable(object, mw05::layout::FEObjectRenderState + sizeof(void*)))
    {
        return false;
    }
    void* state = mw05::GetField<void*>(object, mw05::layout::FEObjectRenderState);
    if (!GameMemory::IsReadable(state, mw05::layout::FERenderStateScaleY + sizeof(float)))
    {
        return false;
    }
    x = mw05::GetField<float>(state, mw05::layout::FERenderStateCenterX);
    y = mw05::GetField<float>(state, mw05::layout::FERenderStateCenterY);
    scaleX = mw05::GetField<float>(state, mw05::layout::FERenderStateScaleX);
    scaleY = mw05::GetField<float>(state, mw05::layout::FERenderStateScaleY);
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(scaleX) && std::isfinite(scaleY) && scaleX > 0.0f &&
           scaleY > 0.0f;
}

bool FEObjectView::SetTransform(float x, float y, float scaleX, float scaleY) const
{
    void* object = m_object;
    if (!GameMemory::IsReadable(object, mw05::layout::FEObjectRenderState + sizeof(void*)) || !std::isfinite(x) || !
        std::isfinite(y) || !std::isfinite(scaleX) || !std::isfinite(scaleY) || scaleX <= 0 || scaleY <= 0)
    {
        return false;
    }
    void* state = mw05::GetField<void*>(object, mw05::layout::FEObjectRenderState);
    if (!GameMemory::IsReadable(state, mw05::layout::FERenderStateScaleY + sizeof(float)))
    {
        return false;
    }
    using Set = void(NFSMOD_CDECL*)(void*, float, float);
    const auto size = reinterpret_cast<Set>(GameMemory::Rebase(mw05::address::function::FEngSetObjectSize));
    const auto center = reinterpret_cast<Set>(GameMemory::Rebase(mw05::address::function::FEngSetObjectCenter));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(size)) || !GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(center)
        ))
    {
        return false;
    }
    // For groups/text, +0x38/+0x3C hold scale; for images they hold dimensions.
    size(object, scaleX, scaleY);
    center(object, x, y);
    return true;
}
} // namespace cpa::nfs
