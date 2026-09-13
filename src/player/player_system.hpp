#pragma once

#include "player/police_player.hpp"
#include "player/police_player_session.hpp"
#include "player/police_player_lifecycle.hpp"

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
    bool IsDrivingSessionActive() const;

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
    CPolicePlayer m_player;
    CPolicePlayerLifecycle m_lifecycle;
    PolicePlayerPursuitSession m_session;
};
} // namespace cpa
