#include "runtime/police_runtime.hpp"

namespace cpa::runtime {

void PoliceRuntime::InstallAbilityKeyPatches() {
    m_abilityKeyPatcher.Update(m_config.m_abilityKeys,
        sizeof(m_config.m_abilityKeys) / sizeof(m_config.m_abilityKeys[0]),
        &LogMessage);
}

}  // namespace cpa::runtime
