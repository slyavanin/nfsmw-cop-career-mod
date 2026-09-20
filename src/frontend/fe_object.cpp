#include "frontend/fe_object.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include <cmath>
namespace cpa::nfs
{
bool FEObjectView::SetVisible(
bool visible) const
{
    using Set = void(CPA_CDECL*)(void*);
    const auto set = GameMemory::RebasedFunction<Set>(
    visible ? game::address::function::FEngShowObject : game::address::function::FEngHideObject);
    if (!GameMemory::IsReadable(m_object) || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(set)))
        return false;
    set(m_object);
    return true;
}
bool FEObjectView::SetColor(
std::uint32_t color) const
{
    void* object = m_object;
    using SetColor = void(CPA_CDECL*)(void*, std::uint32_t);
    const auto setColor = reinterpret_cast<SetColor>(GameMemory::Rebase(game::address::function::SetUiObjectColor));
    if (
    !GameMemory::IsReadable(object, sizeof(void*)) ||
    !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(setColor)))
        return false;
    setColor(object, color);
    return true;
}

bool FEObjectView::GetTransform(
float& x, float& y, float& scaleX, float& scaleY) const
{
    void* object = m_object;
    if (!GameMemory::IsReadable(object, game::layout::FEObjectRenderState + sizeof(void*)))
    {
        return false;
    }
    void* state = game::Field<void*>(object, game::layout::FEObjectRenderState);
    if (!GameMemory::IsReadable(state, game::layout::FERenderStateScaleY + sizeof(float)))
    {
        return false;
    }
    x = game::Field<float>(state, game::layout::FERenderStateCenterX);
    y = game::Field<float>(state, game::layout::FERenderStateCenterY);
    scaleX = game::Field<float>(state, game::layout::FERenderStateScaleX);
    scaleY = game::Field<float>(state, game::layout::FERenderStateScaleY);
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(scaleX) && std::isfinite(scaleY) && scaleX > 0.0f &&
           scaleY > 0.0f;
}

bool FEObjectView::SetTransform(
float x, float y, float scaleX, float scaleY) const
{
    void* object = m_object;
    if (
    !GameMemory::IsReadable(object, game::layout::FEObjectRenderState + sizeof(void*)) || !std::isfinite(x) ||
    !std::isfinite(y) || !std::isfinite(scaleX) || !std::isfinite(scaleY) || scaleX <= 0 || scaleY <= 0)
    {
        return false;
    }
    void* state = game::Field<void*>(object, game::layout::FEObjectRenderState);
    if (!GameMemory::IsReadable(state, game::layout::FERenderStateScaleY + sizeof(float)))
    {
        return false;
    }
    using Set = void(CPA_CDECL*)(void*, float, float);
    const auto size = reinterpret_cast<Set>(GameMemory::Rebase(game::address::function::FEngSetObjectSize));
    const auto center = reinterpret_cast<Set>(GameMemory::Rebase(game::address::function::FEngSetObjectCenter));
    if (
    !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(size)) ||
    !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(center)))
    {
        return false;
    }
    // For groups/text, +0x38/+0x3C hold scale; for images they hold dimensions.
    size(object, scaleX, scaleY);
    center(object, x, y);
    return true;
}

} // namespace cpa::nfs
