#include "ui/feng/feng_screen_factory_table.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Addresses.h>

#include <windows.h>

namespace cpa::nfs
{
bool FEngScreenFactoryTableView::IsValid() const
{
    const auto begin = GameMemory::Rebase(mw05::address::global::FEngScreenFactoryTableBegin);
    const auto end = GameMemory::Rebase(mw05::address::global::FEngScreenFactoryTableEnd);
    return GameMemory::IsReadable(reinterpret_cast<const void*>(begin), end - begin);
}

native::FEngScreenFactoryRecord* FEngScreenFactoryTableView::FindRecord(const char* packageName) const
{
    if (!packageName || !IsValid())
    {
        return nullptr;
    }
    const auto begin = GameMemory::Rebase(mw05::address::global::FEngScreenFactoryTableBegin);
    const auto end = GameMemory::Rebase(mw05::address::global::FEngScreenFactoryTableEnd);
    for (auto address = begin; address < end; address += sizeof(native::FEngScreenFactoryRecord))
    {
        auto* record = reinterpret_cast<native::FEngScreenFactoryRecord*>(address);
        if (GameMemory::IsReadable(record->szPackageName, 1u)
            && lstrcmpiA(record->szPackageName, packageName) == 0)
        {
            return record;
        }
    }
    return nullptr;
}
} // namespace cpa::nfs
