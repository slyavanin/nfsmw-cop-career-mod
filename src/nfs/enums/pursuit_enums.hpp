#pragma once

#include <cstdint>

namespace cpa::nfs {

enum class PursuitStatus : int {
    Unknown = -1,
    InitialChase = 0,
    BackupRequested = 1,
    Cooldown = 2,
    Busted = 3,
    Evaded = 4,
};

}  // namespace cpa::nfs
