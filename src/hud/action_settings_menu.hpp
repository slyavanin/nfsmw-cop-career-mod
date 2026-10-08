#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{
// Borrows a live controls screen during its native callback. Entrypoints must
// have been validated by InstallActionSettings before using this adapter.
class ActionSettingsMenuView final
{
public:
    explicit ActionSettingsMenuView(
        void* screen) :
        m_screen(screen)
    {
    }

    bool AppendRow(std::uint32_t labelHash, int channel) const;
    void UpdateRows(std::size_t count) const;
    void Redraw() const;

private:
    void* m_screen;
};
} // namespace cpa::nfs
