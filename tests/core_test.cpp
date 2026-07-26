#include <windows.h>

#include <cstdlib>

#include "audio/siren_math.hpp"
#include "core/settings.hpp"

namespace {

void Require(bool condition) {
    if (!condition) std::abort();
}

}  // namespace

int main() {
    Require(cpa::ParseVirtualKey("1", 0) == '1');
    Require(cpa::ParseVirtualKey("f12", 0) == VK_F12);
    Require(cpa::ParseVirtualKey("NUMPAD4", 0) == VK_NUMPAD4);
    Require(cpa::ParseVirtualKey("0x31", 0) == '1');
    Require(cpa::ParseVirtualKey("CTRL", 0) == VK_CONTROL);
    Require(cpa::ParseVirtualKey("invalid", VK_SPACE) == VK_SPACE);

    Require(cpa::ClampSirenTimeScale(0.0f) == 1.0f);
    Require(cpa::ClampSirenTimeScale(0.01f) == 0.0625f);
    Require(cpa::ClampSirenTimeScale(8.0f) == 4.0f);
    Require(cpa::CalculateSirenPitchCents(0, 1.0f) == 0);
    Require(cpa::CalculateSirenPitchCents(100, 0.5f) == -1100);
    Require(cpa::CalculateSirenPitchCents(100, 2.0f) == 1300);
    return 0;
}
