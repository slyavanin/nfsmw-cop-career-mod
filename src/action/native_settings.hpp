#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Action/ActionRegistryAbi.h>
#include "action/action_hooks.hpp"
#include <string>

namespace cpa::nfs
{
// Called on the native input thread when the extended registry is published.
bool CanInstallActionSettings();
bool InstallActionSettings(mw05::abi::action_registry::KeyboardChannel* channels);
std::string GetRegisteredActionKeyName(EAction action);
} // namespace cpa::nfs
