#include "nfs/pursuit_intro.hpp"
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
namespace
{
// Verified against installed PE32 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// CameraAI owns the 2.5-second TrackCop action and slow motion.
// Screen flash is a separate native effect (ENISScreenFlash).
constexpr std::uintptr_t kBeginImpact = 0x00469EC0u;
WorldVehicleRef introTarget{};
bool installed = false;

void* PlayerCamera()
{
    auto** listSlot = reinterpret_cast<void***>(GameMemory::Rebase(0x00911300u));
    auto* countSlot = reinterpret_cast<unsigned*>(GameMemory::Rebase(0x00911308u));
    if (!GameMemory::IsReadable(listSlot) || !GameMemory::IsReadable(countSlot)) return nullptr;
    const auto count = *countSlot;
    if (count > 16 || !GameMemory::IsReadable(*listSlot, count * sizeof(void*))) return nullptr;
    for (unsigned i = 0; i < count; ++i)
    {
        auto* camera = (*listSlot)[i];
        if (GameMemory::IsReadable(camera, 0x2C4) && game::Field<int>(camera, 8) == 1)
            return camera;
    }
    return nullptr;
}

bool CPA_FASTCALL IntroLookAt(void* mover, void*, Vector3* position)
{
    auto* camera = PlayerCamera();
    if (camera && game::Field<float>(camera, 0x2B4) > 0.0f &&
        g_pGame->pPlayer->HasPoliceRole() && introTarget.handle)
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
    return reinterpret_cast<FindCopPosition>(GameMemory::Rebase(0x00475170u))(mover, position);
}

void FlashScreen()
{
    // ENISScreenFlash (623500) calls this singleton and thiscall(float).
    // 472B59..472B69 uses the same path with 0.2 seconds for a camera flash.
    using GetScreenEffects = void*(CPA_CDECL*)();
    using ScreenFlash = void(CPA_THISCALL*)(void*, float);
    auto* effects = reinterpret_cast<GetScreenEffects>(GameMemory::Rebase(0x006DFAF0u))();
    if (effects)
        reinterpret_cast<ScreenFlash>(GameMemory::Rebase(0x0073DEF0u))(effects, 0.2f);
}
}

bool InstallPolicePursuitIntro()
{
    if (installed) return true;
    // TrackCopCameraMover::Init calls FindCopPosition(this, Vector3*), ret 4.
    // Intercept only this call; native camera subject/listeners remain untouched.
    constexpr std::uint8_t lookAt[] = {0xE8,0xB6,0xFC,0xFF,0xFF};
    constexpr std::uint8_t impact[] = {0x83,0xEC,0x5C,0x53,0x55,0x56,0x57,0x8B,0xF9};
    constexpr std::uint8_t effects[] = {0x6A,0xFF,0x68,0x14,0xE5,0x87,0x00};
    constexpr std::uint8_t flash[] = {0xD9,0x44,0x24,0x04,0x8B,0x89,0xCC,0x01,0x00,0x00};
    if (!GameMemory::MatchesCode(0x004754B5u, lookAt) ||
        !GameMemory::MatchesCode(kBeginImpact, impact) ||
        !GameMemory::MatchesCode(0x006DFAF0u, effects) ||
        !GameMemory::MatchesCode(0x0073DEF0u, flash)) return false;
    std::array<std::uint8_t, sizeof(lookAt)> patch{0xE8};
    const auto displacement = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&IntroLookAt) -
        GameMemory::Rebase(0x004754B5u) - patch.size());
    std::memcpy(patch.data() + 1, &displacement, sizeof(displacement));
    if (!CodePatcher::Patch(0x004754B5u, lookAt, patch.data(), patch.size(), false)) return false;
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
    if (!camera || game::Field<float>(camera, 0x2B4) > 0.0f ||
        game::Field<float>(camera, 0x2B8) > 0.0f) return false;
    // Match the native cinematic/replay gates in 471BF0 before starting effects.
    auto* cinematic = reinterpret_cast<int*>(GameMemory::Rebase(0x008EE348u));
    auto* replay = reinterpret_cast<void**>(GameMemory::Rebase(0x009885C8u));
    auto* overrideCamera = reinterpret_cast<unsigned char*>(GameMemory::Rebase(0x00911055u));
    if (!GameMemory::IsReadable(cinematic) || !GameMemory::IsReadable(replay) ||
        !GameMemory::IsReadable(overrideCamera) || *cinematic > 0 || *replay || *overrideCamera) return false;
    introTarget = g_pGame->pWorld->TrackVehicle(vehicle);
    if (!introTarget.handle) return false;
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(GameMemory::Rebase(kBeginImpact))(camera);
    FlashScreen();
    return true;
}
}
