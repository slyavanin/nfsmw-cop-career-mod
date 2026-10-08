#pragma once

#include "platform/mw05/feng_screen_factory.hpp"

namespace cpa::nfs
{
// Borrowed stock table. Returned records remain owned by the game; writing a
// factory still requires the caller's existing memory-protection protocol.
class FEngScreenFactoryTableView final
{
public:
    bool IsValid() const;
    FEngScreenFactoryRecord* FindRecord(const char* packageName) const;
};
} // namespace cpa::nfs
