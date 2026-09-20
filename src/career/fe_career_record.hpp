#pragma once
#include "platform/mw05/types.hpp"
namespace cpa::nfs
{
class FECareerRecordView final
{
public:
    explicit FECareerRecordView(
    const native::FECareerRecord* object) :
        m_object(object)
    {
    }
    bool IsFree() const;

private:
    const native::FECareerRecord* m_object;
};
} // namespace cpa::nfs
