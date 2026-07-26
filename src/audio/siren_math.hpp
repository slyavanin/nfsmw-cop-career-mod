#pragma once

namespace cpa {

float ClampSirenTimeScale(float timeScale);
int CalculateSirenPitchCents(int basePitchCents, float timeScale);

}  // namespace cpa
