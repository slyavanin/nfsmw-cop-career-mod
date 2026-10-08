#include "frontend/feng_screen_factory_table.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/addresses.hpp"

#include <windows.h>

namespace cpa::nfs
{
bool FEngScreenFactoryTableView::IsValid() const
{
    const auto begin = GameMemory::Rebase(game::address::global::FEngScreenFactoryTableBegin);
    const auto end = GameMemory::Rebase(game::address::global::FEngScreenFactoryTableEnd);
    return GameMemory::IsReadable(reinterpret_cast<const void*>(begin), end - begin);
}

FEngScreenFactoryRecord* FEngScreenFactoryTableView::FindRecord(const char* packageName) const
{
    if (!packageName || !IsValid())
    {
        return nullptr;
    }
    const auto begin = GameMemory::Rebase(game::address::global::FEngScreenFactoryTableBegin);
    const auto end = GameMemory::Rebase(game::address::global::FEngScreenFactoryTableEnd);
    for (auto address = begin; address < end; address += sizeof(FEngScreenFactoryRecord))
    {
        auto* record = reinterpret_cast<FEngScreenFactoryRecord*>(address);
        if (GameMemory::IsReadable(record->szPackageName, 1u)
            && lstrcmpiA(record->szPackageName, packageName) == 0)
        {
            return record;
        }
    }
    return nullptr;
}
} // namespace cpa::nfs
