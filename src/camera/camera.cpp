#include "camera/camera.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/pursuit_intro.hpp"

#include <cmath>

namespace cpa::nfs
{
using Profile = game::mw05::PursuitCamera;

CameraAIView CameraAIView::GetPlayer()
{
    auto** listSlot = reinterpret_cast<game::CameraAI***>(GameMemory::Rebase(Profile::CameraList));
    auto* countSlot = reinterpret_cast<unsigned*>(GameMemory::Rebase(Profile::CameraCount));
    if (!GameMemory::IsReadable(listSlot) || !GameMemory::IsReadable(countSlot))
    {
        return CameraAIView{};
    }
    const auto count = *countSlot;
    if (count > Profile::MaximumCameras || !GameMemory::IsReadable(*listSlot, count * sizeof(void*)))
    {
        return CameraAIView{};
    }
    for (unsigned i = 0; i < count; ++i)
    {
        auto* camera = (*listSlot)[i];
        if (GameMemory::IsReadable(camera, Profile::Extent) && game::GetField<int>(camera, Profile::ViewId) ==
            Profile::PlayerViewId)
        {
            return CameraAIView(camera);
        }
    }
    return CameraAIView{};
}

bool CameraAIView::IsValid() const
{
    return GameMemory::IsReadable(m_object, Profile::Extent);
}

bool CameraAIView::IsImpactActive() const
{
    return IsValid() && game::GetField<float>(m_object, Profile::ImpactTime) > 0.0f;
}

bool CameraAIView::IsTrackCopActive() const
{
    return IsValid() && game::GetField<float>(m_object, Profile::TrackCopTime) > 0.0f;
}

bool CameraAIView::CanBeginImpact() const
{
    if (!IsValid() || IsImpactActive() || IsTrackCopActive())
    {
        return false;
    }
    // Native cinematic/replay gates in 471BF0.
    const auto* cinematic = reinterpret_cast<const int*>(GameMemory::Rebase(Profile::CinematicCount));
    const auto* replay = reinterpret_cast<void* const*>(GameMemory::Rebase(Profile::Replay));
    const auto* overrideCamera = reinterpret_cast<const unsigned char*>(GameMemory::Rebase(Profile::CameraOverride));
    return GameMemory::IsReadable(cinematic) && GameMemory::IsReadable(replay) && GameMemory::IsReadable(overrideCamera)
           && *cinematic <= 0 && !*replay && !*overrideCamera;
}

bool CameraAIView::BeginImpact() const
{
    if (!CanBeginImpact() || !GameMemory::MatchesCode(Profile::BeginImpact, Profile::BeginImpactSignature))
    {
        return false;
    }
    // Native CameraAI owns the 2.5-second TrackCop action and slow motion.
    using Begin = void(CPA_THISCALL*)(game::CameraAI*);
    GameMemory::GetRebasedFunction<Begin>(Profile::BeginImpact)(m_object);
    return true;
}

bool TrackCopCameraMoverView::FindCopPosition(Vector3* position) const
{
    // Original target of the verified call at 4754B5; thiscall, ret 4.
    using Find = bool(CPA_THISCALL*)(game::TrackCopCameraMover*, Vector3*);
    return GameMemory::GetRebasedFunction<Find>(Profile::FindCopPosition)(m_object, position);
}

Vector3 TrackCopCameraMoverView::ConvertWorldToCameraPosition(const Vector3& position)
{
    // 475273..4752F3: world -> mover coordinates (z, -x, y).
    return {position.z, -position.x, position.y};
}

ScreenEffectsView ScreenEffectsView::Get()
{
    ScreenEffectsView effects;
    if (GameMemory::MatchesCode(Profile::GetScreenEffects, Profile::GetScreenEffectsSignature))
    {
        using GetEffects = void*(CPA_CDECL*)();
        effects.m_object = GameMemory::GetRebasedFunction<GetEffects>(Profile::GetScreenEffects)();
    }
    return effects;
}

bool ScreenEffectsView::Flash(float seconds) const
{
    if (!m_object || !std::isfinite(seconds) || seconds <= 0.0f || !GameMemory::MatchesCode(
            Profile::ScreenFlash,
            Profile::ScreenFlashSignature
        ))
    {
        return false;
    }
    // ENISScreenFlash (623500) uses this singleton and thiscall(float).
    using FlashScreen = void(CPA_THISCALL*)(void*, float);
    GameMemory::GetRebasedFunction<FlashScreen>(Profile::ScreenFlash)(m_object, seconds);
    return true;
}
} // namespace cpa::nfs
