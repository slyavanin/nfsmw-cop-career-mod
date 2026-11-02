#pragma once

#include "action/action.hpp"

#include <cstdint>

namespace cpa::nfs
{
bool InstallActionHooks();

// Installation validates contracts only. Native allocation/publication occurs
// at the next input pump, before device and action mapping updates.
bool InstallActionRegistryHooks();
void RestoreActionRegistryHooks();
void InitializeActionRegistry();
void PrepareActionKeyboard(void* keyboard);
bool InvokeRegisteredAction(EAction action, float value, std::int32_t slot);
} // namespace cpa::nfs
