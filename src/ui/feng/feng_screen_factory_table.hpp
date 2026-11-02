#pragma once
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/Types/FEngScreenFactory.h>

namespace cpa::nfs
{
// Borrowed stock table. Returned records remain owned by the game; writing a
// factory still requires the caller's existing memory-protection protocol.
class FEngScreenFactoryTableView final
{
public:
    bool IsValid() const;
    native::FEngScreenFactoryRecord* FindRecord(const char* packageName) const;
};
} // namespace cpa::nfs
