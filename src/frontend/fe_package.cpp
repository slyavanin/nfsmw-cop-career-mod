#include "frontend/fe_package.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
bool FEPackageView::IsValid() const
{
    return GameMemory::IsReadable(m_package, game::layout::FEPackageObjectTail + sizeof(void*));
}

const char* FEPackageView::GetName() const
{
    return IsValid() ? game::GetField<const char*>(m_package, game::layout::FEPackageName) : nullptr;
}

FEObjectView FEPackageView::FindObject(std::uint32_t hash) const
{
    using Find = native::FEObject*(CPA_THISCALL*)(native::FEPackage*, std::uint32_t);
    const auto find = GameMemory::GetRebasedFunction<Find>(game::address::function::FEPackageFindObjectByHash);
    return FEObjectView(
        IsValid() && GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(find))
            ? find(m_package, hash)
            : nullptr
    );
}

bool FEPackageView::CloneObjectAfter(
    FEObjectView source, std::uint32_t name) const
{
    if (!IsValid() || !source.IsValid())
    {
        return false;
    }
    const auto clone = source.Clone(false);
    if (!clone.IsValid())
    {
        return false;
    }
    clone.SetNameHash(name);
    clone.ClearCachedObject();
    void* original = source.GetNativeObject();
    void* object = clone.GetNativeObject();
    void* next = game::GetField<void*>(original, game::layout::FEObjectNext);
    game::GetField<void*>(object, game::layout::FEObjectPrevious) = original;
    game::GetField<void*>(object, game::layout::FEObjectNext) = next;
    game::GetField<void*>(original, game::layout::FEObjectNext) = object;
    if (GameMemory::IsReadable(next, game::layout::FEObjectPrevious + sizeof(void*)))
    {
        game::GetField<void*>(next, game::layout::FEObjectPrevious) = object;
    }
    if (game::GetField<void*>(m_package, game::layout::FEPackageObjectTail) == original)
    {
        game::GetField<void*>(m_package, game::layout::FEPackageObjectTail) = object;
    }
    ++game::GetField<std::uint32_t>(m_package, game::layout::FEPackageObjectCount);
    return FindObject(name).IsValid();
}

} // namespace cpa::nfs
