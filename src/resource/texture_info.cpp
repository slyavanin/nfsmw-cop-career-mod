#include "resource/texture_info.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
TextureInfoView TextureInfoView::FindLoaded(std::uint32_t hash)
{
    using Find = native::TextureInfo*(NFSMOD_CDECL*)(std::uint32_t, int, int);
    const auto call = GameMemory::GetRebasedFunction<Find>(mw05::address::function::GetTextureInfo);
    return TextureInfoView(
        GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(call)) ? call(hash, 0, 0) : nullptr
    );
}

bool TextureInfoView::Matches(std::uint32_t hash) const
{
    return GameMemory::IsReadable(m_object, mw05::layout::TextureInfoSize) && mw05::GetField<std::uint32_t>(
               m_object,
               mw05::layout::TextureInfoNameHash
           ) == hash;
}
} // namespace cpa::nfs
