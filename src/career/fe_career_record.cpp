#include "career/fe_career_record.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
bool FECareerRecordView::IsFree() const
{
    return GameMemory::IsReadable(m_object, 1) && game::GetField<std::uint8_t>(m_object, 0) ==
           game::car_record::InvalidIndex;
}
} // namespace cpa::nfs
