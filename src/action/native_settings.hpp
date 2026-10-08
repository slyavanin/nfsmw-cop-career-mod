#pragma once
#include "platform/mw05/action_registry.hpp"
#include <string>

namespace cpa::nfs
{
// Called on the native input thread when the extended registry is published.
bool CanInstallActionSettings();
bool InstallActionSettings(action_registry::KeyboardChannel* channels);
std::string GetRegisteredActionKeyName(EAction action);
} // namespace cpa::nfs
