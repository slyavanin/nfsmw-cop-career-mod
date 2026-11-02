#include "ui/feng/frontend_screen.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
const char* FrontendScreenView::GetPackageName() const
{
    return GameMemory::IsReadable(m_object, mw05::layout::FrontendScreenPackageName + sizeof(void*))
               ? mw05::GetField<const char*>(m_object, mw05::layout::FrontendScreenPackageName)
               : nullptr;
}
} // namespace cpa::nfs
