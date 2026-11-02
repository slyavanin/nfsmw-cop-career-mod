#include "ui/feng/feng_manager.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
FEngManagerView FEngManagerView::Get()
{
    auto** slot = reinterpret_cast<native::FEngManager**>(GameMemory::Rebase(mw05::address::global::FEngManager));
    if (!GameMemory::IsReadable(slot) || !GameMemory::IsReadable(*slot))
    {
        return FEngManagerView(nullptr);
    }
    return FEngManagerView(GameMemory::IsReadable(mw05::GetField<void*>(*slot, 0u)) ? *slot : nullptr);
}

FEPackageView FEngManagerView::FindPackage(const char* name) const
{
    using Find = native::FEPackage*(NFSMOD_THISCALL*)(native::FEngManager*, const char*);
    const auto find = GameMemory::GetRebasedFunction<Find>(mw05::address::function::FEngFindPackage);
    return FEPackageView(
        m_manager && name && GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(find))
            ? find(m_manager, name)
            : nullptr
    );
}
} // namespace cpa::nfs
