#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>
namespace cpa::nfs
{
class GRaceBinView final
{
public:
    explicit GRaceBinView(
    native::GRaceBin* object = nullptr) :
        m_object(object)
    {
    }
    static GRaceBinView Find(unsigned number);
    static GRaceBinView FindForEvent(native::GRaceParameters* parameters);
    bool IsValid() const;
    int GetNumber() const;
    bool RaceWinsComplete() const;
    unsigned GetRivalRaceCount() const;
    std::uint32_t GetRivalRaceKey(unsigned index) const;

private:
    native::GRaceBin* m_object = nullptr;
};
} // namespace cpa::nfs
