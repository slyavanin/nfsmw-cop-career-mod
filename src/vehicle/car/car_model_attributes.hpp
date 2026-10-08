#pragma once

#include <cstdint>

namespace cpa::nfs
{
// Local operations over native pvehicle attributes; not an invented EA class
// layout. Temporary Attrib::Instance references are released before returning.
class CarModelAttributes final
{
public:
    static bool IsAvailable();
    // Caller supplies the lowercase collection name. Outputs are only usable
    // on success; no native attribute pointers escape this operation.
    static bool Resolve(const char* name, std::uint32_t& frontendKey, std::uint32_t& pvehicleKey);
    static bool CanLoad(std::uint32_t frontendKey, std::uint32_t pvehicleKey);
    // Requires IsAvailable; key naming policy belongs to the caller.
    static std::uint32_t HashName(const char* name);
};
} // namespace cpa::nfs
