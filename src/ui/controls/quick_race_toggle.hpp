#pragma once
#include <cstdint>

namespace cpa::nfs
{
// Borrowed toggle created by CMenuControls::AddMenuToggle and owned by the native
// screen. CMenuControls validates and retains its replacement vtable for the game lifetime.
class QuickRaceToggleView final
{
public:
    explicit QuickRaceToggleView(void* object) :
        m_object(object)
    {
    }

    bool IsValid() const;
    void MarkChanged() const;
    void SetText(const char* label, const char* value) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
