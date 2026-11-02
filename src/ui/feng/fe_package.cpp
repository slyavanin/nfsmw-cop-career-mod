#include "ui/feng/fe_package.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
bool FEPackageView::IsValid() const
{
    return GameMemory::IsReadable(m_package, mw05::layout::FEPackageObjectTail + sizeof(void*));
}

const char* FEPackageView::GetName() const
{
    return IsValid() ? mw05::GetField<const char*>(m_package, mw05::layout::FEPackageName) : nullptr;
}

FEObjectView FEPackageView::FindObject(std::uint32_t hash) const
{
    using Find = native::FEObject*(NFSMOD_THISCALL*)(native::FEPackage*, std::uint32_t);
    const auto find = GameMemory::GetRebasedFunction<Find>(mw05::address::function::FEPackageFindObjectByHash);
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
    void* next = mw05::GetField<void*>(original, mw05::layout::FEObjectNext);
    mw05::GetField<void*>(object, mw05::layout::FEObjectPrevious) = original;
    mw05::GetField<void*>(object, mw05::layout::FEObjectNext) = next;
    mw05::GetField<void*>(original, mw05::layout::FEObjectNext) = object;
    if (GameMemory::IsReadable(next, mw05::layout::FEObjectPrevious + sizeof(void*)))
    {
        mw05::GetField<void*>(next, mw05::layout::FEObjectPrevious) = object;
    }
    if (mw05::GetField<void*>(m_package, mw05::layout::FEPackageObjectTail) == original)
    {
        mw05::GetField<void*>(m_package, mw05::layout::FEPackageObjectTail) = object;
    }
    ++mw05::GetField<std::uint32_t>(m_package, mw05::layout::FEPackageObjectCount);
    return FindObject(name).IsValid();
}

} // namespace cpa::nfs
