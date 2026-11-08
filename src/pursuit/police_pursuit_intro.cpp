#include "pursuit/police_pursuit_intro.hpp"
#include <NFSMODSDK/Game.MW05/Camera/Camera.h>
#include <NFSMODSDK/Game.MW05/Pursuit/PursuitIntroAbi.h>
#include "platform/sdk.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include "world/world_vehicle_ref.hpp"

#include <array>
#include <cstring>
#include <cmath>

namespace cpa
{
using nfs::CameraAI;
using nfs::TrackCopCameraMover;
using nfs::ScreenEffects;
using nfs::IVehicle;
using PursuitCameraProfile = mw05::abi::PursuitCamera;

namespace
{
// Verified against installed PE32 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// CameraAI owns the 2.5-second TrackCop action and slow motion.
// Screen flash is a separate native effect (ENISScreenFlash).
constexpr std::uintptr_t kBeginImpact = PursuitCameraProfile::BeginImpact;
WorldVehicleRef introTarget{};
bool installed = false;

bool NFSMOD_FASTCALL GetIntroLookAt(native::TrackCopCameraMover* mover, void*, Vector3* position)
{
    const auto camera = CameraAI::GetPlayer();
    if (camera.IsImpactActive() && g_pGame->pPlayer->HasPoliceRole() && introTarget.handle)
    {
        // Keep the player's camera subject intact. TrackCop separately selects
        // the vehicle to look AT in 475170; replacing GetSimable changes the
        // camera's frame of reference but still leaves it searching for cops.
        const auto vehicle = g_pGame->pWorld->ResolveVehicle(introTarget);
        if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed()
            || !g_pGame->pPursuit->ReadStatus().IsActive()
            || g_pGame->pPursuit->ReadStatus().activeTarget != vehicle.GetSimable().GetNativeObject())
        {
            return false;
        }
        const auto* worldPosition = vehicle.GetPosition();
        if (!position || !GameMemory::IsReadable(worldPosition, sizeof(Vector3)) || !std::isfinite(worldPosition->x) ||
            !std::isfinite(worldPosition->y) || !std::isfinite(worldPosition->z))
        {
            return false;
        }
        // Same world -> camera conversion as 475273..4752F3: (z, -x, y).
        *position = TrackCopCameraMover::ConvertWorldToCameraPosition(*worldPosition);
        return true;
    }
    return TrackCopCameraMover(mover).FindCopPosition(position);
}
} // namespace

bool PolicePursuitIntro::Install()
{
    if (installed)
    {
        return true;
    }
    // TrackCopCameraMover::Init calls FindCopPosition(this, Vector3*), ret 4.
    // Intercept only this call; native camera subject/listeners remain untouched.

    if (!GameMemory::MatchesCode(PursuitCameraProfile::TrackCopLookAtCall, PursuitCameraProfile::TrackCopLookAtCallSignature) || !
        GameMemory::MatchesCode(kBeginImpact, PursuitCameraProfile::BeginImpactSignature) || !GameMemory::MatchesCode(
            PursuitCameraProfile::GetScreenEffects,
            PursuitCameraProfile::GetScreenEffectsSignature
        ) || !GameMemory::MatchesCode(PursuitCameraProfile::ScreenFlash, PursuitCameraProfile::ScreenFlashSignature))
    {
        return false;
    }
    std::array<std::uint8_t, sizeof(PursuitCameraProfile::TrackCopLookAtCallSignature)> patch{0xE8};
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&GetIntroLookAt) - GameMemory::Rebase(PursuitCameraProfile::TrackCopLookAtCall) - patch.
        size());
    std::memcpy(patch.data() + 1, &displacement, sizeof(displacement));
    if (!CodePatcher::Patch(
        PursuitCameraProfile::TrackCopLookAtCall,
        PursuitCameraProfile::TrackCopLookAtCallSignature,
        patch.data(),
        patch.size(),
        false
    ))
    {
        return false;
    }
    installed = true;
    return true;
}

bool PolicePursuitIntro::Start(native::IVehicle* target)
{
    if (!installed || !g_pGame->pWorld->IsAvailable() || !g_pGame->pPlayer->HasPoliceRole() || g_pGame->pSound->
        IsGameAudioPaused() || g_pGame->pUI->pFrontend->IsServiceScreenActive())
    {
        return false;
    }
    const auto vehicle = IVehicle(target);
    if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed())
    {
        return false;
    }
    const auto camera = CameraAI::GetPlayer();
    if (!camera.CanBeginImpact())
    {
        return false;
    }
    introTarget = g_pGame->pWorld->TrackVehicle(vehicle);
    if (!introTarget.handle)
    {
        return false;
    }
    if (!camera.BeginImpact())
    {
        introTarget = {};
        return false;
    }
    // Stock camera-flash duration at 472B59..472B69; optional visual effect.
    ScreenEffects::Get().Flash(0.2f);
    return true;
}
}
