#pragma once
#include <cstdint>

namespace cpa::nfs
{
class CarTypeDatabaseView final
{
public:
    static bool Find(std::uint32_t modelHash, int& carType);
};
} // namespace cpa::nfs
