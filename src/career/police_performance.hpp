#pragma once

#include "campaign/police_career.hpp"
#include "core/calling_conventions.hpp"
#include "core/function_detour.hpp"
#include <array>

namespace cpa::career
{
class CPolicePerformance final
{
public:
    bool Install(void (*logger)(const char*));

private:
    static bool CPA_FASTCALL IsPartLocked(void* manager, void*, void* part, int level);
    static std::uint32_t CPA_FASTCALL UnlockHash(void* manager, void*, int menu, int level);
    static bool ResolveText(void* owner, std::uint32_t hash, const char*& text);
    FunctionDetour m_locked;
    FunctionDetour m_unlockHash;
    std::array<std::array<char, 512>, kPoliceCareerRankCount> m_text{};
    bool m_installed = false;
};
} // namespace cpa::career
