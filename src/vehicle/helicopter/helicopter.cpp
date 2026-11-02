#include "platform/sdk.hpp"
#include "vehicle/helicopter/helicopter.hpp"
#include "pursuit/perpetrator.hpp"

namespace cpa
{
native::Attrib::Gen::pursuitlevels* CHelicopter::ResolveTargetLevelProfile(native::IPerpetrator* target)
{
    return nfs::IPerpetratorView(target).GetLevelProfile();
}
}
