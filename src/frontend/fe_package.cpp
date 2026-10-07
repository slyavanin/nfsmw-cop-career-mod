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
    return IsValid() ? game::Field<const char*>(m_package, game::layout::FEPackageName) : nullptr;
}

FEObjectView FEPackageView::FindObject(std::uint32_t hash) const
{
    using Find = native::FEObject*(CPA_THISCALL*)(native::FEPackage*, std::uint32_t);
    const auto find = GameMemory::RebasedFunction<Find>(game::address::function::FEPackageFindObjectByHash);
    return FEObjectView(
        IsValid() && GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(find))
            ? find(m_package, hash)
            : nullptr
    );
}

} // namespace cpa::nfs
