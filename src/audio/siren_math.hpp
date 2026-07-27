#pragma once

namespace cpa {

class SirenMath final {
public:
    static float ClampTimeScale(float timeScale);
    static int CalculatePitchCents(
        int basePitchCents, float timeScale);
};

}  // namespace cpa
