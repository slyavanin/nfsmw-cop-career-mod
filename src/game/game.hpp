#pragma once
#include "platform/sdk.hpp"

#include "audio/sound_system.hpp"
#include "career/phone.hpp"
#include "career/career_system.hpp"
#include "ui/ui_system.hpp"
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
#include "weapon/weapon_system.hpp"
#include "weapon/equipment_profile.hpp"
#include "weapon/equipment_shop.hpp"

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
    CUISystem m_ui;
    CWorldSystem m_world;
    nfs::CVehicleSystem m_vehicles;
    nfs::CPhysicsSystem m_physics;
    nfs::CAISystem m_ai;
    CPlayerSystem m_player;
    nfs::Phone m_phone;
    runtime::CSoundSystem m_sound;
    runtime::CCareerSystem m_career;
    runtime::CRaceSystem m_race;
    runtime::CPursuitSystem m_pursuit;
    CWeaponSystem m_weapons;
    CEquipmentProfile m_equipmentProfile;
    CEquipmentShop m_equipmentShop;

public:
    CGame();
    ~CGame();
    CGame(const CGame&) = delete;
    CGame& operator=(const CGame&) = delete;

    runtime::CPlatformSystem* const pPlatform = &m_platform;
    CInputSystem* const pInput = &m_input;
    CActionSystem* const pActions = &m_actions;
    CResourceSystem* const pResources = &m_resources;
    CUISystem* const pUI = &m_ui;
    CWorldSystem* const pWorld = &m_world;
    nfs::CVehicleSystem* const pVehicles = &m_vehicles;
    nfs::CPhysicsSystem* const pPhysics = &m_physics;
    nfs::CAISystem* const pAI = &m_ai;
    CPlayerSystem* const pPlayer = &m_player;
    nfs::Phone* const pPhone = &m_phone;
    runtime::CSoundSystem* const pSound = &m_sound;
    runtime::CCareerSystem* const pCareer = &m_career;
    runtime::CRaceSystem* const pRace = &m_race;
    runtime::CPursuitSystem* const pPursuit = &m_pursuit;
    CWeaponSystem* const pWeapons = &m_weapons;
    CEquipmentProfile* const pEquipmentProfile = &m_equipmentProfile;
    CEquipmentShop* const pEquipmentShop = &m_equipmentShop;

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
