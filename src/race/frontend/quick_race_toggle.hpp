#pragma once
#include <cstdint>
namespace cpa::nfs
{
// Native screen owns a toggle after AddToScreen. The supplied vtable must
// remain valid until the game deletes the option; native delete is preserved.
// Entry points and replacement table are checked by CQuickRaceOptions::Install.
class QuickRaceToggleView final
{
public:
    explicit QuickRaceToggleView(
    void* object) :
        m_object(object)
    {
    }
    static QuickRaceToggleView Create(std::uintptr_t* table);
    bool IsValid() const;
    void AddToScreen(void* screen) const;
    void MarkChanged() const;
    void SetText(const char* label, const char* value) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
