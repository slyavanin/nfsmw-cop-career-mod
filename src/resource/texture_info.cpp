#include "resource/texture_info.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
TextureInfoView TextureInfoView::FindLoaded(std::uint32_t hash)
{
    using Find = native::TextureInfo*(CPA_CDECL*)(std::uint32_t, int, int);
    const auto call = GameMemory::GetRebasedFunction<Find>(game::address::function::GetTextureInfo);
    return TextureInfoView(
        GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(call)) ? call(hash, 0, 0) : nullptr
    );
}

bool TextureInfoView::Matches(std::uint32_t hash) const
{
    return GameMemory::IsReadable(m_object, game::layout::TextureInfoSize) && game::GetField<std::uint32_t>(
               m_object,
               game::layout::TextureInfoNameHash
           ) == hash;
}
} // namespace cpa::nfs
