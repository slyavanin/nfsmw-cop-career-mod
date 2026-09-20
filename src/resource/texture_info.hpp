#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>
namespace cpa::nfs
{
class TextureInfoView final
{
public:
    static TextureInfoView FindLoaded(std::uint32_t hash);
    bool Matches(std::uint32_t hash) const;

private:
    explicit TextureInfoView(
    native::TextureInfo* object) :
        m_object(object)
    {
    }
    native::TextureInfo* m_object;
};
} // namespace cpa::nfs
