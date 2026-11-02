#pragma once
#include "platform/sdk.hpp"
#include <cstdint>

namespace cpa::nfs
{
class CareerRaceRecordView final
{
public:
    explicit CareerRaceRecordView(const native::CareerRaceRecord* record) :
        m_record(record)
    {
    }

    std::uint32_t GetEventKey() const;
    bool IsEmpty() const;
    bool HasWon() const;

private:
    const native::CareerRaceRecord* m_record;
};
} // namespace cpa::nfs
