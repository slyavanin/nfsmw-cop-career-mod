#pragma once

#include <cstdint>

namespace cpa::nfs
{

enum EPolicePlayerMinimapState
{
    ePPMS_Patrol = 0,
    ePPMS_Pursuit
};

enum EPlayerMinimapMarker
{
    ePMM_Primary = 0,
    ePMM_Overlay
};

// Non-owning object view over the game's HudMinimap instance. Native lifetime
// remains controlled by FE/HUD code; this wrapper is valid only for the
// duration of the hooked HudMinimap::Tick call.
class CHudMinimap final
{
public:
    explicit CHudMinimap(void* pNativeMinimap);

    bool IsValid() const;
    void* GetNativeObject() const;
    void* GetPlayerMarker(EPlayerMinimapMarker marker) const;
    std::uint32_t GetColorCycle() const;

    bool SetPolicePlayerState(EPolicePlayerMinimapState state);

    static std::uint32_t ResolvePolicePlayerColor(
        EPolicePlayerMinimapState state,
        std::uint32_t nColorCycle);

private:
    bool SetMarkerColor(void* pMarker, std::uint32_t color) const;

    void* m_pNativeMinimap = nullptr;
};

} // namespace cpa::nfs
