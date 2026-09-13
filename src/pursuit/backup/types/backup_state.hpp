#pragma once

#include "nfs/mw05/types.hpp"

namespace cpa::runtime
{
struct BackupState
{
    native::IPursuit* m_pBackupPursuit = nullptr;
    bool m_bBackupSpawnObserved = false;
};
} // namespace cpa::runtime
