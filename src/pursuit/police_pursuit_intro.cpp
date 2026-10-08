#include "pursuit/police_pursuit_intro.hpp"
#include "camera/camera.hpp"
#include "platform/mw05/pursuit_intro.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "game/game.hpp"
#include "vehicle/vehicle.hpp"
#include "world/world_vehicle_ref.hpp"

#include <array>
#include <cstring>
#include <cmath>

namespace cpa
{
using nfs::CameraAIView;
using nfs::TrackCopCameraMoverView;
using nfs::ScreenEffectsView;
using nfs::IVehicleView;
using PursuitCamera = game::mw05::PursuitCamera;

namespace
{
// Verified against installed PE32 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// CameraAI owns the 2.5-second TrackCop action and slow motion.
// Screen flash is a separate native effect (ENISScreenFlash).
constexpr std::uintptr_t kBeginImpact = PursuitCamera::BeginImpact;
WorldVehicleRef introTarget{};
bool installed = false;

bool CPA_FASTCALL GetIntroLookAt(game::TrackCopCameraMover* mover, void*, Vector3* position)
{
    const auto camera = CameraAIView::GetPlayer();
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
        *position = TrackCopCameraMoverView::ConvertWorldToCameraPosition(*worldPosition);
        return true;
    }
    return TrackCopCameraMoverView(mover).FindCopPosition(position);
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

    if (!GameMemory::MatchesCode(PursuitCamera::TrackCopLookAtCall, PursuitCamera::TrackCopLookAtCallSignature) || !
        GameMemory::MatchesCode(kBeginImpact, PursuitCamera::BeginImpactSignature) || !GameMemory::MatchesCode(
            PursuitCamera::GetScreenEffects,
            PursuitCamera::GetScreenEffectsSignature
        ) || !GameMemory::MatchesCode(PursuitCamera::ScreenFlash, PursuitCamera::ScreenFlashSignature))
    {
        return false;
    }
    std::array<std::uint8_t, sizeof(PursuitCamera::TrackCopLookAtCallSignature)> patch{0xE8};
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&GetIntroLookAt) - GameMemory::Rebase(PursuitCamera::TrackCopLookAtCall) - patch.
        size());
    std::memcpy(patch.data() + 1, &displacement, sizeof(displacement));
    if (!CodePatcher::Patch(
        PursuitCamera::TrackCopLookAtCall,
        PursuitCamera::TrackCopLookAtCallSignature,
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
    const auto vehicle = IVehicleView(target);
    if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed())
    {
        return false;
    }
    const auto camera = CameraAIView::GetPlayer();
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
    ScreenEffectsView::Get().Flash(0.2f);
    return true;
}
}
