#pragma once

#include "player/police_player.hpp"
#include "player/police_player_session.hpp"
#include "player/police_player_lifecycle.hpp"
#include "player/enums/player_role.hpp"

namespace cpa
{
// Owns the plugin's player binding and lifecycle. Native PlayerCar is borrowed.
class CPlayerSystem final
{
public:
    CPlayerSystem();
    CPlayerSystem(const CPlayerSystem&) = delete;
    CPlayerSystem& operator=(const CPlayerSystem&) = delete;

    nfs::ISimableView GetSimable() const;

    // Career branch or explicit offline Quick Race choice, never the car model.
    bool HasPoliceRole() const;
    PlayerRole QuickRaceRole() const;
    void SetQuickRaceRole(PlayerRole role);
    void ResetQuickRaceRole();

    CPolicePlayer& PolicePlayer()
    {
        return m_player;
    }

    const CPolicePlayer& PolicePlayer() const
    {
        return m_player;
    }

    CPolicePlayerLifecycle& Lifecycle()
    {
        return m_lifecycle;
    }

    const CPolicePlayerLifecycle& Lifecycle() const
    {
        return m_lifecycle;
    }

    PolicePlayerPursuitSession& Session()
    {
        return m_session;
    }

    const PolicePlayerPursuitSession& Session() const
    {
        return m_session;
    }

private:
    PlayerRole m_quickRaceRole = PlayerRole::Racer;
    void* m_quickRaceProfile = nullptr;
    CPolicePlayer m_player;
    CPolicePlayerLifecycle m_lifecycle;
    PolicePlayerPursuitSession m_session;
};
} // namespace cpa
