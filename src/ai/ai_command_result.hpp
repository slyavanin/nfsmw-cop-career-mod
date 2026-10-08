#pragma once

namespace cpa::nfs
{
// Submitted means the native call ran, not that the simulation confirmed it.
enum class AICommandResult
{
    Submitted,
    Unsupported,
    InvalidUnit,
    InvalidTarget,
    InvalidContext,
};
} // namespace cpa::nfs
