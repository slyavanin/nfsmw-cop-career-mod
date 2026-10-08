#pragma once

#include "audio/sound_system.hpp"
#include "career/phone.hpp"
#include "career/career_system.hpp"
#include "frontend/frontend_system.hpp"
#include "hud/hud_system.hpp"
#include "input/input_system.hpp"
#include "action/action_system.hpp"
#include "ai/ai_system.hpp"
#include "physics/physics_system.hpp"
#include "player/player_system.hpp"
#include "pursuit/pursuit_system.hpp"
#include "race/race_system.hpp"
#include "resource/resource_system.hpp"
#include "game/platform_system.hpp"
#include "vehicle/vehicle_system.hpp"
#include "world/world_system.hpp"

namespace cpa
{
// Process-lifetime owner and entry point. Constructors initialize plugin state
// only; Initialize starts native integration after every system exists.
class CGame final
{
    runtime::CPlatformSystem m_platform;
    CInputSystem m_input;
    CActionSystem m_actions;
    CResourceSystem m_resources;
    CFrontendSystem m_frontend;
    CWorldSystem m_world;
    nfs::CVehicleSystem m_vehicles;
    nfs::CPhysicsSystem m_physics;
    nfs::CAISystem m_ai;
    CPlayerSystem m_player;
    nfs::Phone m_phone;
    runtime::CSoundSystem m_sound;
    runtime::CHudSystem m_hud;
    runtime::CCareerSystem m_career;
    runtime::CRaceSystem m_race;
    runtime::CPursuitSystem m_pursuit;

public:
    CGame();
    ~CGame();
    CGame(const CGame&) = delete;
    CGame& operator=(const CGame&) = delete;

    runtime::CPlatformSystem* const pPlatform = &m_platform;
    CInputSystem* const pInput = &m_input;
    CActionSystem* const pActions = &m_actions;
    CResourceSystem* const pResources = &m_resources;
    CFrontendSystem* const pFrontend = &m_frontend;
    CWorldSystem* const pWorld = &m_world;
    nfs::CVehicleSystem* const pVehicles = &m_vehicles;
    nfs::CPhysicsSystem* const pPhysics = &m_physics;
    nfs::CAISystem* const pAI = &m_ai;
    CPlayerSystem* const pPlayer = &m_player;
    nfs::Phone* const pPhone = &m_phone;
    runtime::CSoundSystem* const pSound = &m_sound;
    runtime::CHudSystem* const pHUD = &m_hud;
    runtime::CCareerSystem* const pCareer = &m_career;
    runtime::CRaceSystem* const pRace = &m_race;
    runtime::CPursuitSystem* const pPursuit = &m_pursuit;

    DWORD Initialize();
    void RefreshWorld();
    void OnHudTick(native::HudWidgetArray* hud, std::uint32_t argument1, std::uint32_t argument2);

private:
    bool InitializePlatform();
    void InitializeCareerProfile();
    void InitializeResources();
    void InitializeVehicleAudio();
    bool ReloadConfigurationAfterStartup();
    void InitializeFrontend();
    bool InitializePursuit();
    bool InitializePoliceSpeech();
    bool InitializeHud();
    bool InitializePlayer();
    void InitializeMinimap();
    void InitializeRaceVehicles();
    void InitializeAudioUpdates();
    void InitializeRaceCompletion();
    void InitializePhysics();
    void InitializePoliceAI();
    void InitializePursuitMusic();

    void OnBeforeNativeHudTick(nfs::CHudWidgetArray& hud);
    void OnAfterNativeHudTick(nfs::CHudWidgetArray& hud);
};

extern CGame* const g_pGame;
} // namespace cpa
