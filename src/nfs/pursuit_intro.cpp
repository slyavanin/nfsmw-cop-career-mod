#include "nfs/pursuit_intro.hpp"
#include "nfs/mw05/pursuit_intro.hpp"
#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "game/game.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/vehicle.hpp"
#include "world/world_vehicle_ref.hpp"

#include <array>
#include <cstring>
#include <cmath>

namespace cpa::nfs
{
using PursuitCamera = game::mw05::PursuitCamera;
namespace
{
// Verified against installed PE32 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// CameraAI owns the 2.5-second TrackCop action and slow motion.
// Screen flash is a separate native effect (ENISScreenFlash).
constexpr std::uintptr_t kBeginImpact = PursuitCamera::BeginImpact;
WorldVehicleRef introTarget{};
bool installed = false;

void* PlayerCamera()
{
    auto** listSlot = reinterpret_cast<void***>(GameMemory::Rebase(PursuitCamera::CameraList));
    auto* countSlot = reinterpret_cast<unsigned*>(GameMemory::Rebase(PursuitCamera::CameraCount));
    if (!GameMemory::IsReadable(listSlot) || !GameMemory::IsReadable(countSlot)) return nullptr;
    const auto count = *countSlot;
    if (count > PursuitCamera::MaximumCameras || !GameMemory::IsReadable(*listSlot, count * sizeof(void*)))
        return nullptr;
    for (unsigned i = 0; i < count; ++i)
    {
        auto* camera = (*listSlot)[i];
        if (
        GameMemory::IsReadable(camera, PursuitCamera::Extent) &&
        game::Field<int>(camera, PursuitCamera::ViewId) == PursuitCamera::PlayerViewId)
            return camera;
    }
    return nullptr;
}

bool CPA_FASTCALL IntroLookAt(void* mover, void*, Vector3* position)
{
    auto* camera = PlayerCamera();
    if (
    camera && game::Field<float>(camera, PursuitCamera::ImpactTime) > 0.0f && g_pGame->pPlayer->HasPoliceRole() &&
    introTarget.handle)
    {
        // Keep the player's camera subject intact. TrackCop separately selects
        // the vehicle to look AT in 475170; replacing GetSimable changes the
        // camera's frame of reference but still leaves it searching for cops.
        const auto vehicle = g_pGame->pWorld->ResolveVehicle(introTarget);
        if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed() ||
            !g_pGame->pPlayer->Session().IsActive() ||
            g_pGame->pPlayer->Session().activeTarget != vehicle.GetSimable().GetNativeObject())
            return false;
        const auto* worldPosition = vehicle.GetPosition();
        if (!position || !GameMemory::IsReadable(worldPosition, sizeof(Vector3)) ||
            !std::isfinite(worldPosition->x) || !std::isfinite(worldPosition->y) ||
            !std::isfinite(worldPosition->z)) return false;
        // Same world -> camera conversion as 475273..4752F3: (z, -x, y).
        *position = {worldPosition->z, -worldPosition->x, worldPosition->y};
        return true;
    }
    using FindCopPosition = bool(CPA_THISCALL*)(void*, Vector3*);
    return reinterpret_cast<FindCopPosition>(GameMemory::Rebase(PursuitCamera::FindCopPosition))(mover, position);
}

void FlashScreen()
{
    // ENISScreenFlash (623500) calls this singleton and thiscall(float).
    // 472B59..472B69 uses the same path with 0.2 seconds for a camera flash.
    using GetScreenEffects = void*(CPA_CDECL*)();
    using ScreenFlash = void(CPA_THISCALL*)(void*, float);
    auto* effects = reinterpret_cast<GetScreenEffects>(GameMemory::Rebase(PursuitCamera::GetScreenEffects))();
    if (effects)
        reinterpret_cast<ScreenFlash>(GameMemory::Rebase(PursuitCamera::ScreenFlash))(effects, 0.2f);
}
}

bool InstallPolicePursuitIntro()
{
    if (installed) return true;
    // TrackCopCameraMover::Init calls FindCopPosition(this, Vector3*), ret 4.
    // Intercept only this call; native camera subject/listeners remain untouched.

    if (
    !GameMemory::MatchesCode(PursuitCamera::TrackCopLookAtCall, PursuitCamera::TrackCopLookAtCallSignature) ||
    !GameMemory::MatchesCode(kBeginImpact, PursuitCamera::BeginImpactSignature) ||
    !GameMemory::MatchesCode(PursuitCamera::GetScreenEffects, PursuitCamera::GetScreenEffectsSignature) ||
    !GameMemory::MatchesCode(PursuitCamera::ScreenFlash, PursuitCamera::ScreenFlashSignature))
        return false;
    std::array<std::uint8_t, sizeof(PursuitCamera::TrackCopLookAtCallSignature)> patch{0xE8};
    const auto displacement = static_cast<std::int32_t>(
    reinterpret_cast<std::uintptr_t>(&IntroLookAt) - GameMemory::Rebase(PursuitCamera::TrackCopLookAtCall) -
    patch.size());
    std::memcpy(patch.data() + 1, &displacement, sizeof(displacement));
    if (!CodePatcher::Patch(
        PursuitCamera::TrackCopLookAtCall,
        PursuitCamera::TrackCopLookAtCallSignature,
        patch.data(),
        patch.size(),
        false))
        return false;
    installed = true;
    return true;
}

bool StartPolicePursuitIntro(native::IVehicle* target)
{
    if (!installed || !g_pGame->pWorld->IsAvailable() || !g_pGame->pPlayer->HasPoliceRole() ||
        g_pGame->pSound->IsGameAudioPaused() || CPoliceHUD::IsServiceScreenActive()) return false;
    const auto vehicle = IVehicleView(target);
    if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed()) return false;
    auto* camera = PlayerCamera();
    if (
    !camera || game::Field<float>(camera, PursuitCamera::ImpactTime) > 0.0f ||
    game::Field<float>(camera, PursuitCamera::TrackCopTime) > 0.0f)
        return false;
    // Match the native cinematic/replay gates in 471BF0 before starting effects.
    auto* cinematic = reinterpret_cast<int*>(GameMemory::Rebase(PursuitCamera::CinematicCount));
    auto* replay = reinterpret_cast<void**>(GameMemory::Rebase(PursuitCamera::Replay));
    auto* overrideCamera = reinterpret_cast<unsigned char*>(GameMemory::Rebase(PursuitCamera::CameraOverride));
    if (!GameMemory::IsReadable(cinematic) || !GameMemory::IsReadable(replay) ||
        !GameMemory::IsReadable(overrideCamera) || *cinematic > 0 || *replay || *overrideCamera) return false;
    introTarget = g_pGame->pWorld->TrackVehicle(vehicle);
    if (!introTarget.handle) return false;
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(GameMemory::Rebase(kBeginImpact))(camera);
    FlashScreen();
    return true;
}
}
