#pragma once

#include <windows.h>
#include <cstddef>
#include "contracts/ability_key_binding.hpp"

namespace cpa::hooks {

// Owns ReworkExtras instruction discovery and bounded patch retries.
class AbilityKeyPatcher final {
public:
    using LogSink = void (*)(const char*);
    void Update(AbilityKeyBinding* bindings, std::size_t count, LogSink log);

private:
    bool m_installed = false;
    bool m_mismatchLogged = false;
    DWORD m_nextAttempt = 0;
    unsigned m_attempts = 0;
};

}  // namespace cpa::hooks
