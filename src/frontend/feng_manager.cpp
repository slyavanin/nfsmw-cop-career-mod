#include "frontend/feng_manager.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
namespace cpa::nfs
{
FEngManagerView FEngManagerView::Get()
{
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::FEngManager));
    if (!GameMemory::IsReadable(slot) || !GameMemory::IsReadable(*slot))
        return FEngManagerView(nullptr);
    return FEngManagerView(GameMemory::IsReadable(*static_cast<void**>(*slot)) ? *slot : nullptr);
}
FEPackageView FEngManagerView::FindPackage(
const char* name) const
{
    using Find = void*(CPA_THISCALL*)(void*, const char*);
    const auto find = GameMemory::RebasedFunction<Find>(game::address::function::FEngFindPackage);
    return FEPackageView(
    m_manager && name && GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(find)) ? find(m_manager, name)
                                                                                              : nullptr);
}
} // namespace cpa::nfs
