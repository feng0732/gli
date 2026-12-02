#pragma once

#include "convert_func.hpp"

namespace gli{
namespace detail
{
	template <typename textureType, typename T, qualifier P>
	struct clear
	{
		static void call(textureType & Texture, typename convert<textureType, T, P>::writeFunc Write, vec<4, T, P> const& Color)
		{
			GLI_ASSERT(Write);

			texture const ConvertTexel(Texture.target(), Texture.format(), texture::extent_type(1), 1, 1, 1);
			textureType Texel(ConvertTexel);
			Write(Texel, typename textureType::extent_type(0), 0, 0, 0, Color);

			// Write each image of the view individually: a view might isolate a subset
			// of levels, faces or layers which isn't a single contiguous memory range
			// of the storage. The stride of an image is the size of its level.
			size_t const BlockSize(block_size(Texture.format()));
			for(texture::size_type LayerIndex = 0, LayerCount = Texture.layers(); LayerIndex < LayerCount; ++LayerIndex)
			for(texture::size_type FaceIndex = 0, FaceCount = Texture.faces(); FaceIndex < FaceCount; ++FaceIndex)
			for(texture::size_type LevelIndex = 0, LevelCount = Texture.levels(); LevelIndex < LevelCount; ++LevelIndex)
			{
				std::uint8_t* Data = static_cast<std::uint8_t*>(Texture.data(LayerIndex, FaceIndex, LevelIndex));
				for(size_t BlockIndex = 0, BlockCount = Texture.size(LevelIndex) / BlockSize; BlockIndex < BlockCount; ++BlockIndex)
					memcpy(Data + BlockIndex * BlockSize, Texel.data(), BlockSize);
			}
		}
	};
}//namespace detail
}//namespace gli
