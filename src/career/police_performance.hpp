#pragma once
#include "platform/mw05/types.hpp"

#include "career/police_career.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/function_detour.hpp"
#include "vehicle/car/customization/performance_parts.hpp"
#include <array>

namespace cpa::career
{
class CPolicePerformance final
{
public:
    struct Configuration
    {
        // Physics part type, then normalized package level minus one.
        std::array<std::array<std::uint8_t, 4>, 7> rankIndices{};
    };

    static Configuration GetDefaultConfiguration();
    bool Configure(const Configuration& configuration);
    bool Install(void (*logger)(const char*));

private:
    std::size_t GetRequiredRank(nfs::PerformancePartType type, int level) const;
    static bool CPA_FASTCALL IsPartLocked(
        native::CarCustomizeManager* manager,
        void*,
        native::SelectablePart* part,
        int level
    );
    static std::uint32_t CPA_FASTCALL UnlockHash(native::CarCustomizeManager* manager, void*, int menu, int level);
    static bool ResolveText(void* owner, std::uint32_t hash, const char*& text);
    FunctionDetour m_locked;
    FunctionDetour m_unlockHash;
    std::array<std::array<char, 512>, kPoliceCareerRankCount> m_text{};
    Configuration m_configuration{};
    bool m_installed = false;
};
} // namespace cpa::career
