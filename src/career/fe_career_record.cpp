#include "career/fe_career_record.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
bool FECareerRecordView::IsFree() const
{
    return GameMemory::IsReadable(m_object, 1) && mw05::GetField<std::uint8_t>(m_object, 0) ==
           mw05::car_record::InvalidIndex;
}
} // namespace cpa::nfs
