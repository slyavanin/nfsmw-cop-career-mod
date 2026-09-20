#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>
namespace cpa::nfs
{
class CareerRaceRecordView final
{
public:
    explicit CareerRaceRecordView(
    const native::CareerRaceRecord* record) :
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
