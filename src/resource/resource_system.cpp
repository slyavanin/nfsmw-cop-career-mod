#include "resource/resource_system.hpp"

namespace cpa
{
namespace
{
constexpr char kInGameArchive[] = "GLOBAL\\INGAMEB.LZC";
constexpr char kFrontEndArchive[] = "FRONTEND\\FRONTB.LZC";
constexpr char kPoliceHudArchive[] = "SCRIPTS\\CopPlayerAlly\\Assets\\CopPlayerHUD.lzc";
constexpr char kPoliceCareerIconPack[] = "SCRIPTS\\CopPlayerAlly\\Assets\\PoliceCareerIcon.bin";
constexpr char kPoliceFrontendArchive[] = "SCRIPTS\\CopPlayerAlly\\Assets\\CopPlayerFrontend.lzc";

constexpr std::uint32_t kGlobalPhase = 1u;
constexpr std::uint32_t kGlobalMemoryClass = 0u;
constexpr std::uint32_t kInGamePhase = 3u;
constexpr std::uint32_t kCompressedMemoryClass = 9u;
}

bool CResourceSystem::Install(CLzcResourceLoader::LogFn log, CLzcResourceLoader::ResourceCompletionFn iconCompleted)
{
    using Format = CLzcResourceLoader::EFormat;
    if (m_hud == CLzcResourceLoader::InvalidResource)
    {
        m_hud = m_loader.Register(
            {
                "police_hud",
                kPoliceHudArchive,
                kInGameArchive,
                Format::Jdlz,
                true,
                true,
                kInGamePhase,
                kCompressedMemoryClass,
                nullptr,
                nullptr
            }
        );
        m_icon = m_loader.Register(
            {
                "police_career_icon",
                kPoliceCareerIconPack,
                kFrontEndArchive,
                Format::TexturePack,
                false,
                true,
                kGlobalPhase,
                kGlobalMemoryClass,
                nullptr,
                iconCompleted
            }
        );
        m_frontend = m_loader.Register(
            {
                "police_frontend",
                kPoliceFrontendArchive,
                kFrontEndArchive,
                Format::Jdlz,
                true,
                false,
                0u,
                0u,
                nullptr,
                nullptr
            }
        );
    }
    if (m_hud == CLzcResourceLoader::InvalidResource || m_icon == CLzcResourceLoader::InvalidResource || m_frontend ==
        CLzcResourceLoader::InvalidResource)
    {
        return false;
    }
    return m_loader.Install(log);
}
} // namespace cpa
