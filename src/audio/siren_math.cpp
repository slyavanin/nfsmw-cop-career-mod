#include "audio/siren_math.hpp"

#include <cmath>

namespace cpa
{
namespace
{
constexpr float kMinimumTimeScale = 0.0625f;
constexpr float kMaximumTimeScale = 4.0f;
constexpr float kCentsPerOctave = 1200.0f;
} // namespace

float SirenMath::ClampTimeScale(float timeScale)
{
    if (!std::isfinite(timeScale) || timeScale <= 0.0f)
    {
        return 1.0f;
    }
    if (timeScale < kMinimumTimeScale)
    {
        return kMinimumTimeScale;
    }
    if (timeScale > kMaximumTimeScale)
    {
        return kMaximumTimeScale;
    }
    return timeScale;
}

int SirenMath::CalculatePitchCents(int basePitchCents, float timeScale)
{
    return basePitchCents + static_cast<int>(std::lround(kCentsPerOctave * std::log2(ClampTimeScale(timeScale))));
}
} // namespace cpa
