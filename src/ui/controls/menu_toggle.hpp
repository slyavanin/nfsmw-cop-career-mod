#pragma once

#include <string>

namespace cpa::runtime
{
// One logical boolean setting. Strings are copied by CMenuControls; callbacks must remain
// valid for the game's lifetime. State is read again after onChanged returns.
// Callbacks run on the frontend thread and must not close/rebuild the screen.
struct MenuToggle
{
    std::string id;
    std::string label;
    std::wstring russianLabel;
    std::string falseLabel = "Off";
    std::wstring russianFalseLabel = L"Выкл.";
    std::string trueLabel = "On";
    std::wstring russianTrueLabel = L"Вкл.";
    bool (*getValue)() = nullptr;
    void (*onChanged)(bool value) = nullptr;
    bool (*canChange)() = nullptr;
};
} // namespace cpa::runtime
