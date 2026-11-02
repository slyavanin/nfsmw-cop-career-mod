#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Vehicle/VehiclePerformanceAbi.h>
#include "career/police_performance.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FrontendDatabase.h>
#include <NFSMODSDK/Game.MW05/Vehicle/PerformanceParts.h>
#include <cstdio>
#include <cwchar>

namespace cpa::career
{
namespace
{
constexpr std::uint32_t rankTextBase = 0xC9F12000u;

bool IsActive()
{
    return g_pGame->pCareer->HasActivePoliceCareer()
        && nfs::FrontendDatabase::Get().HasMenuMode(mw05::frontend_mode::MainMenuSubA);
}
} // namespace

CPolicePerformance::Configuration CPolicePerformance::GetDefaultConfiguration()
{
    Configuration configuration{};
    const auto count = PoliceCareerProgression::GetRanks().size();
    for (std::size_t type = 0; type < configuration.rankIndices.size(); ++type)
    {
        const auto packages = static_cast<std::size_t>(nfs::GetPerformancePackageCount(
            static_cast<nfs::PerformancePartType>(type)
        ));
        for (std::size_t level = 1; level <= packages; ++level)
        {
            configuration.rankIndices[type][level - 1] = static_cast<std::uint8_t>(
                (level * (count - 1) + packages - 1) / packages);
        }
    }
    return configuration;
}

bool CPolicePerformance::Configure(const Configuration& configuration)
{
    for (std::size_t type = 0; type < configuration.rankIndices.size(); ++type)
    {
        const auto packages = static_cast<std::size_t>(nfs::GetPerformancePackageCount(
            static_cast<nfs::PerformancePartType>(type)
        ));
        const auto& ranks = configuration.rankIndices[type];
        for (std::size_t level = 0; level < packages; ++level)
        {
            if (ranks[level] >= PoliceCareerProgression::GetRanks().size() || (level && ranks[level] < ranks[level - 1]))
            {
                return false;
            }
        }
    }
    m_configuration = configuration;
    return true;
}

bool CPolicePerformance::Install(void (*logger)(const char*))
{
    if (m_installed)
    {
        return true;
    }
    // Verified against speed.exe SHA256 325304a2cdd5...: whole instructions,
    // no relative operands. IsPartLocked and GetUnlockHash both return with ret 8.

    auto& language = *g_pGame->pUI->pLanguage;
    if (!GameMemory::MatchesCode(
            mw05::address::function::GetPhysicsUpgradeMaxLevel,
            mw05::abi::VehiclePerformance::GetPhysicsUpgradeMaxLevelSignature
        ) || !language.AddTextSource(&ResolveText, this))
    {
        if (logger)
        {
            logger("Police performance unlocks unavailable: dependency or text provider rejected");
        }
        return false;
    }
    if (!m_locked.Attach(
            mw05::address::function::IsCustomizationPartLocked,
            reinterpret_cast<const void*>(&IsPartLocked),
            mw05::abi::VehiclePerformance::IsCustomizationPartLockedSignature,
            sizeof(mw05::abi::VehiclePerformance::IsCustomizationPartLockedSignature)
        ) || !m_unlockHash.Attach(
            mw05::address::function::GetCustomizationUnlockHash,
            reinterpret_cast<const void*>(&UnlockHash),
            mw05::abi::VehiclePerformance::GetCustomizationUnlockHashSignature,
            sizeof(mw05::abi::VehiclePerformance::GetCustomizationUnlockHashSignature)
        ))
    {
        m_locked.Restore();
        m_unlockHash.Restore();
        language.RemoveTextSource(this);
        if (logger)
        {
            logger("Police performance unlock hooks rejected: executable signature mismatch or patch failure");
        }
        return false;
    }
    m_installed = true;
    if (logger)
    {
        logger("Police performance packages now unlock by service rank");
    }
    return true;
}

std::size_t CPolicePerformance::GetRequiredRank(nfs::PerformancePartType type, int level) const
{
    return m_configuration.rankIndices[static_cast<std::size_t>(type)][level - 1];
}

bool NFSMOD_FASTCALL CPolicePerformance::IsPartLocked(
    native::CarCustomizeManager* manager,
    void*,
    native::SelectablePart* part,
    int nativeLevel
)
{
    auto& self = *g_pGame->pCareer->pPerformance;
    nfs::PerformancePartType type{};
    int level = 0;
    if (IsActive() && nfs::CarCustomizeManager(manager).ReadPerformancePackage(
            nfs::SelectablePart(part),
            type,
            level
        ))
    {
        if (!level)
        {
            return false;
        }
        const auto& rank = PoliceCareerProgression::GetRanks()[self.GetRequiredRank(type, level)];
        return g_pGame->pCareer->GetPoliceCareerProfile().GetState().nExperience < rank.experienceRequired;
    }
    using Original = bool(NFSMOD_THISCALL*)(void*, void*, int);
    return reinterpret_cast<Original>(self.m_locked.trampoline)(manager, part, nativeLevel);
}

std::uint32_t NFSMOD_FASTCALL CPolicePerformance::UnlockHash(
    native::CarCustomizeManager* manager,
    void*,
    int menu,
    int level
)
{
    auto& self = *g_pGame->pCareer->pPerformance;
    nfs::PerformancePartType type{};
    if (IsActive() && nfs::GetPerformanceMenuType(menu, type) && level > 0 && level <= nfs::GetPerformancePackageCount(type))
    {
        return rankTextBase + static_cast<std::uint32_t>(self.GetRequiredRank(type, level));
    }
    using Original = std::uint32_t(NFSMOD_THISCALL*)(void*, int, int);
    return reinterpret_cast<Original>(self.m_unlockHash.trampoline)(manager, menu, level);
}

bool CPolicePerformance::ResolveText(void* owner, std::uint32_t hash, const char*& text)
{
    const auto index = hash - rankTextBase;
    const auto& ranks = PoliceCareerProgression::GetRanks();
    if (index >= ranks.size())
    {
        return false;
    }
    auto& self = *static_cast<CPolicePerformance*>(owner);
    auto& buffer = self.m_text[index];
    const auto& rank = ranks[index];
    auto& language = *g_pGame->pUI->pLanguage;
    std::snprintf(
        buffer.data(),
        buffer.size(),
        "Unlocks at service rank %u: %s (%lu XP).",
        static_cast<unsigned>(rank.rank),
        rank.displayName,
        static_cast<unsigned long>(rank.experienceRequired)
    );
    if (language.IsLanguage(mw05::frontend_language::Russian))
    {
        wchar_t russian[512]{};
        std::swprintf(
            russian,
            512,
            L"Откроется на ранге %u: %ls (%lu XP).",
            static_cast<unsigned>(rank.rank),
            rank.russianDisplayName,
            static_cast<unsigned long>(rank.experienceRequired)
        );
        char encoded[512]{};
        if (language.EncodeText(russian, encoded, sizeof(encoded)))
        {
            std::snprintf(buffer.data(), buffer.size(), "%s", encoded);
        }
    }
    text = buffer.data();
    return true;
}
} // namespace cpa::career
