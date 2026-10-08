#include "frontend/frontend_screen.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
const char* FrontendScreenView::GetPackageName() const
{
    return GameMemory::IsReadable(m_object, game::layout::FrontendScreenPackageName + sizeof(void*))
               ? game::GetField<const char*>(m_object, game::layout::FrontendScreenPackageName)
               : nullptr;
}
} // namespace cpa::nfs
