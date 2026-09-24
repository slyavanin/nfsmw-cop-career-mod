#pragma once

#include <windows.h>
#include <cstddef>
#include "player/ability_key_binding.hpp"

namespace cpa::hooks
{
// Owns ReworkExtras instruction discovery and bounded patch retries.
class AbilityKeyPatcher final
{
public:
    using LogSink = void (*)(const char*);
    void Update(AbilityKeyBinding* bindings, std::size_t count, LogSink log);

private:
    struct ModuleImage
    {
        std::uint8_t* base = nullptr;
        std::size_t size = 0;
    };
    enum class PatchStatus
    {
        Deferred,
        PartiallyApplied,
        Applied
    };
    // Describes one application attempt; successful writes are retained for retries.
    struct PatchResult
    {
        PatchStatus status;
        std::size_t writtenCount;
    };
    bool BeginAttempt();
    static ModuleImage ResolveModuleImage();
    bool PrepareBindings(const ModuleImage& image, AbilityKeyBinding* bindings, std::size_t count, LogSink log);
    static PatchResult ApplyBindings(const AbilityKeyBinding* bindings, std::size_t count);
    bool m_partialLogged = false;
    bool m_installed = false;
    bool m_mismatchLogged = false;
    DWORD m_nextAttempt = 0;
    unsigned m_attempts = 0;
};
} // namespace cpa::hooks
