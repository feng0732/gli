#include <gli/load.hpp>
#include <gli/save.hpp>
#include <gli/convert.hpp>
#include <gli/comparison.hpp>
#include <gli/core/bc.hpp>
#include <gli/core/s3tc.hpp>
#include <gli/texture2d.hpp>
#include <gli/duplicate.hpp>
#include <gli/generate_mipmaps.hpp>
#include <glm/gtc/epsilon.hpp>
#include <glm/gtx/vec_swizzle.hpp>
#include <cmath>
#include <cstddef>
#include <ctime>
#include <limits>
#include <vector>

namespace
{
	std::string path(const char* filename)
	{
		return std::string(SOURCE_DIR) + "/data/" + filename;
	}

	struct params
	{
		params(std::string const & Filename, gli::format Format)
			: Filename(Filename)
			, Format(Format)
		{}

		std::string Filename;
		gli::format Format;
	};
}//namespace

bool convert_rgb32f_rgb9e5(const char* FilenameSrc, const char* FilenameDst)
{
	if(FilenameDst == NULL)
		return false;
	if(std::strstr(FilenameDst, ".dds") != nullptr || std::strstr(FilenameDst, ".ktx") != nullptr)
		return false;

	gli::texture2d TextureSource(gli::load(FilenameSrc));
	if(TextureSource.empty())
		return false;
	if(TextureSource.format() != gli::FORMAT_RGB16_SFLOAT_PACK16 && TextureSource.format() != gli::FORMAT_RGB32_SFLOAT_PACK32)
		return false;

	gli::texture2d TextureMipmaped = gli::generate_mipmaps(TextureSource, gli::FILTER_LINEAR);
	gli::texture2d TextureConverted = gli::convert(TextureMipmaped, gli::FORMAT_RGB9E5_UFLOAT_PACK32);

	gli::save(TextureConverted, FilenameDst);

	return true;
}

namespace r8unorm
{
	int test()
	{
		int Error(0);

		gli::texture2d A(gli::FORMAT_R8_UNORM_PACK8, gli::extent2d(2), 1);
		A.store(gli::extent2d(0, 0), 0, glm::u8vec1(192));
		A.store(gli::extent2d(1, 0), 0, glm::u8vec1(255));
		A.store(gli::extent2d(1, 1), 0, glm::u8vec1(0));
		A.store(gli::extent2d(0, 1), 0, glm::u8vec1(16));

		gli::texture2d const B = gli::convert(A, gli::FORMAT_RGBA8_UNORM_PACK8);
		gli::texture2d const C = gli::convert(B, gli::FORMAT_R8_UNORM_PACK8);
		Error += A == C ? 0 : 1;

		gli::texture2d const D = gli::convert(A, gli::FORMAT_RGB8_UNORM_PACK8);
		gli::texture2d const E = gli::convert(D, gli::FORMAT_R8_UNORM_PACK8);
		Error += A == E ? 0 : 1;

		gli::texture2d const F = gli::convert(A, gli::FORMAT_RG8_UNORM_PACK8);
		gli::texture2d const G = gli::convert(F, gli::FORMAT_R8_UNORM_PACK8);
		Error += A == G ? 0 : 1;

		return Error;
	}
}//namespace r8unorm

namespace rg8unorm
{
	int test()
	{
		int Error(0);

		gli::texture2d A(gli::FORMAT_RG8_UNORM_PACK8, gli::extent2d(2), 1);
		A.store(gli::extent2d(0, 0), 0, glm::u8vec2(192, 48));
		A.store(gli::extent2d(1, 0), 0, glm::u8vec2(255, 128));
		A.store(gli::extent2d(1, 1), 0, glm::u8vec2(0, 128));
		A.store(gli::extent2d(0, 1), 0, glm::u8vec2(16, 48));

		gli::texture2d const B = gli::convert(A, gli::FORMAT_RGBA8_UNORM_PACK8);
		gli::texture2d const C = gli::convert(B, gli::FORMAT_RG8_UNORM_PACK8);
		Error += A == C ? 0 : 1;

		gli::texture2d const D = gli::convert(A, gli::FORMAT_RGB8_UNORM_PACK8);
		gli::texture2d const E = gli::convert(D, gli::FORMAT_RG8_UNORM_PACK8);
		Error += A == E ? 0 : 1;

		return Error;
	}
}//namespace rg8unorm

namespace rgb8unorm
{
	int test()
	{
		int Error(0);

		gli::texture2d A(gli::FORMAT_RGB8_UNORM_PACK8, gli::extent2d(2), 1);
		A.store(gli::extent2d(0, 0), 0, glm::u8vec3(192, 48, 16));
		A.store(gli::extent2d(1, 0), 0, glm::u8vec3(255, 128, 0));
		A.store(gli::extent2d(1, 1), 0, glm::u8vec3(0, 128, 255));
		A.store(gli::extent2d(0, 1), 0, glm::u8vec3(16, 48, 192));

		gli::texture2d const B = gli::convert(A, gli::FORMAT_RGBA8_UNORM_PACK8);
		gli::texture2d const C = gli::convert(B, gli::FORMAT_RGB8_UNORM_PACK8);

		Error += A == C ? 0 : 1;

		return Error;
	}
}//namespace rgb8unorm

namespace r16unorm
{
	int test()
	{
		int Error(0);

		gli::texture2d A(gli::FORMAT_R16_UNORM_PACK16, gli::extent2d(2), 1);
		A.store(gli::extent2d(0, 0), 0, glm::u16vec1(0x7777));
		A.store(gli::extent2d(1, 0), 0, glm::u16vec1(0x1111));
		A.store(gli::extent2d(1, 1), 0, glm::u16vec1(0x5555));
		A.store(gli::extent2d(0, 1), 0, glm::u16vec1(0x3333));

		gli::texture2d const B = gli::convert(A, gli::FORMAT_RGBA16_UNORM_PACK16);
		gli::texture2d const C = gli::convert(B, gli::FORMAT_R16_UNORM_PACK16);

		Error += A == C ? 0 : 1;

		return Error;
	}
}//namespace r16unorm

namespace rg16unorm
{
	int test()
	{
		int Error(0);

		gli::texture2d A(gli::FORMAT_RG16_UNORM_PACK16, gli::extent2d(2), 1);
		A.store(gli::extent2d(0, 0), 0, glm::u16vec2(0x7777, 0x5555));
		A.store(gli::extent2d(1, 0), 0, glm::u16vec2(0x1111, 0x3333));
		A.store(gli::extent2d(1, 1), 0, glm::u16vec2(0x5555, 0x2222));
		A.store(gli::extent2d(0, 1), 0, glm::u16vec2(0xaaaa, 0xcccc));

		gli::texture2d const B = gli::convert(A, gli::FORMAT_RGBA16_UNORM_PACK16);
		gli::texture2d const C = gli::convert(B, gli::FORMAT_RG16_UNORM_PACK16);

		Error += A == C ? 0 : 1;

		return Error;
	}
}//namespace rg16unorm

namespace rgb16unorm
{
	int test()
	{
		int Error(0);

		gli::texture2d A(gli::FORMAT_RGB16_UNORM_PACK16, gli::extent2d(2), 1);
		A.store(gli::extent2d(0, 0), 0, glm::u16vec3(0x7777, 0x5555, 0x3333));
		A.store(gli::extent2d(1, 0), 0, glm::u16vec3(0x1111, 0x3333, 0x5555));
		A.store(gli::extent2d(1, 1), 0, glm::u16vec3(0x5555, 0x2222, 0xbbbb));
		A.store(gli::extent2d(0, 1), 0, glm::u16vec3(0xaaaa, 0xcccc, 0xeeee));

		gli::texture2d const B = gli::convert(A, gli::FORMAT_RGBA16_UNORM_PACK16);
		gli::texture2d const C = gli::convert(B, gli::FORMAT_RGB16_UNORM_PACK16);

		Error += A == C ? 0 : 1;

		return Error;
	}
}//namespace rgb16unorm

namespace rgb10a2norm
{
	int test()
	{
		int Error = 0;

		{
			gli::texture1d TextureSrc(gli::FORMAT_RGB10A2_UNORM_PACK32, gli::texture1d::extent_type(4));
			TextureSrc.clear(glm::u8vec4(255, 127, 0, 255));

			gli::texture1d TextureDst = gli::convert(TextureSrc, gli::FORMAT_RGB10A2_UNORM_PACK32);

			Error += TextureSrc == TextureDst ? 0 : 1;
		}

		{
			gli::texture1d_array TextureSrc(gli::FORMAT_RGB10A2_UNORM_PACK32, gli::texture1d_array::extent_type(4), 2);
			TextureSrc.clear(glm::u8vec4(255, 127, 0, 255));

			gli::texture1d_array TextureDst = gli::convert(TextureSrc, gli::FORMAT_RGB10A2_UNORM_PACK32);

			Error += TextureSrc == TextureDst ? 0 : 1;
		}

		{
			gli::texture2d TextureSrc(gli::FORMAT_RGB10A2_UNORM_PACK32, gli::texture2d::extent_type(4));
			TextureSrc.clear(glm::u8vec4(255, 127, 0, 255));

			gli::texture2d TextureDst = gli::convert(TextureSrc, gli::FORMAT_RGB10A2_UNORM_PACK32);

			Error += TextureSrc == TextureDst ? 0 : 1;
		}

		{
			gli::texture2d_array TextureSrc(gli::FORMAT_RGB10A2_UNORM_PACK32, gli::texture2d_array::extent_type(4), 2);
			TextureSrc.clear(glm::u8vec4(255, 127, 0, 255));

			gli::texture2d_array TextureDst = gli::convert(TextureSrc, gli::FORMAT_RGB10A2_UNORM_PACK32);

			Error += TextureSrc == TextureDst ? 0 : 1;
		}

		{
			gli::texture3d TextureSrc(gli::FORMAT_RGB10A2_UNORM_PACK32, gli::texture3d::extent_type(4));
			TextureSrc.clear(glm::u8vec4(255, 127, 0, 255));

			gli::texture3d TextureDst = gli::convert(TextureSrc, gli::FORMAT_RGB10A2_UNORM_PACK32);

			Error += TextureSrc == TextureDst ? 0 : 1;
		}

		{
			gli::texture_cube TextureSrc(gli::FORMAT_RGB10A2_UNORM_PACK32, gli::texture_cube::extent_type(4), 2);
			TextureSrc.clear(glm::u8vec4(255, 127, 0, 255));

			gli::texture_cube TextureDst = gli::convert(TextureSrc, gli::FORMAT_RGB10A2_UNORM_PACK32);

			Error += TextureSrc == TextureDst ? 0 : 1;
		}

		{
			gli::texture_cube_array TextureSrc(gli::FORMAT_RGB10A2_UNORM_PACK32, gli::texture_cube_array::extent_type(4), 2);
			TextureSrc.clear(glm::u8vec4(255, 127, 0, 255));

			gli::texture_cube_array TextureDst = gli::convert(TextureSrc, gli::FORMAT_RGB10A2_UNORM_PACK32);

			Error += TextureSrc == TextureDst ? 0 : 1;
		}

		return Error;
	}
}//namespace rgb10a2norm

namespace rgba_dxt1unorm
{
	int test()
	{
		int Error = 0;

		{
			gli::texture2d TextureSrc(gli::load_dds(path("kueken7_rgba_dxt1_unorm.dds")));
			GLI_ASSERT(!TextureSrc.empty());

			gli::texture2d TextureDst = gli::convert(TextureSrc, gli::FORMAT_RGBA8_UNORM_PACK8);
			gli::save_dds(TextureDst, "kueken7_rgba_dxt1_unorm_decompressed_a.dds");

			gli::texture2d TextureDecompressed(gli::load("kueken7_rgba_dxt1_unorm_decompressed_a.dds"));
			Error += TextureDecompressed == TextureDst ? 0 : 1;

			gli::texture2d TextureBlack(gli::duplicate(TextureDecompressed));
			TextureBlack.clear(glm::u8vec4(0, 0, 0, 255));
			Error += TextureDecompressed != TextureBlack ? 0 : 1;
		}

		{
			gli::texture2d TextureCompressed(gli::load(path("kueken7_rgba_dxt1_unorm.dds")));
			GLI_ASSERT(!TextureCompressed.empty());

			gli::texture2d TextureDecompressed(gli::load(path("kueken7_rgba_dxt1_unorm_decompressed.dds")));
			GLI_ASSERT(!TextureDecompressed.empty());

			GLI_ASSERT(TextureCompressed.extent() == TextureDecompressed.extent());
			GLI_ASSERT(TextureCompressed.levels() == TextureDecompressed.levels());

			gli::texture2d TextureLocalDecompressed(TextureDecompressed.format(), TextureDecompressed.extent(), TextureDecompressed.levels(), TextureDecompressed.swizzles());

			GLI_ASSERT(sizeof(gli::detail::dxt1_block) == gli::block_size(gli::FORMAT_RGBA_DXT1_UNORM_BLOCK8));

			// decompress
			gli::extent2d BlockExtent;
			{
				gli::extent3d TempExtent = gli::block_extent(gli::FORMAT_RGBA_DXT1_UNORM_BLOCK8);
				BlockExtent.x = TempExtent.x;
				BlockExtent.y = TempExtent.y;
			}

			for(size_t Level = 0; Level < TextureCompressed.levels(); ++Level)
			{
				gli::extent2d TexelCoord;
				gli::extent2d BlockCoord;
				gli::extent2d LevelExtent = TextureCompressed.extent(Level);
				gli::extent2d LevelExtentInBlocks = glm::max(gli::extent2d(1, 1), LevelExtent / BlockExtent);
				for(BlockCoord.y = 0, TexelCoord.y = 0; BlockCoord.y < LevelExtentInBlocks.y; ++BlockCoord.y, TexelCoord.y += BlockExtent.y)
				{
					for(BlockCoord.x = 0, TexelCoord.x = 0; BlockCoord.x < LevelExtentInBlocks.x; ++BlockCoord.x, TexelCoord.x += BlockExtent.x)
					{
						const gli::detail::dxt1_block *DXT1Block = TextureCompressed.data<gli::detail::dxt1_block>(0, 0, Level) + (BlockCoord.y * LevelExtentInBlocks.x + BlockCoord.x);
						const gli::detail::texel_block4x4 DecompressedBlock = gli::detail::decompress_dxt1_block(*DXT1Block);

						gli::extent2d DecompressedBlockCoord;
						for(DecompressedBlockCoord.y = 0; DecompressedBlockCoord.y < glm::min(4, LevelExtent.y); ++DecompressedBlockCoord.y)
						{
							for(DecompressedBlockCoord.x = 0; DecompressedBlockCoord.x < glm::min(4, LevelExtent.x); ++DecompressedBlockCoord.x)
							{
								TextureLocalDecompressed.store(TexelCoord + DecompressedBlockCoord, Level, glm::u8vec4(glm::round(DecompressedBlock.Texel[DecompressedBlockCoord.y][DecompressedBlockCoord.x] * 255.0f)));
							}
						}
					}
				}
			}

			Error += (TextureDecompressed == TextureLocalDecompressed) ? 0 : 1;
		
			// Test converting through the convertFunc interface
			// sampling at the corners of each level
			for(int Level = 0; Level < TextureDecompressed.levels(); ++Level)
			{
				gli::extent2d TexelCoord;
				gli::extent2d LevelExtent = TextureDecompressed.extent(Level);
				for(TexelCoord.y = 0; TexelCoord.y < LevelExtent.y; TexelCoord.y += glm::max(1, LevelExtent.y - 1))
				{
					for(TexelCoord.x = 0; TexelCoord.x < LevelExtent.x; TexelCoord.x += glm::max(1, LevelExtent.x - 1))
					{
						glm::u8vec4 ColorFromCompressed = glm::u8vec4(glm::round(gli::detail::convertFunc<gli::texture2d, float, 4, std::uint8_t, glm::defaultp, gli::detail::CONVERT_MODE_DXT1UNORM, true>::fetch(TextureCompressed, TexelCoord, 0, 0, Level) * 255.0f));
						glm::u8vec4 ColorFromDecompressed = TextureDecompressed.load<glm::u8vec4>(TexelCoord, Level);

						Error += (ColorFromCompressed == ColorFromDecompressed) ? 0 : 1;
					}
				}
			}
		}

		return Error;
	}
}//namespace rgba_dxt1unorm

namespace rgba_dxt3unorm
{
	int test()
	{
		int Error = 0;

		{
			gli::texture2d TextureSrc(gli::load_dds(path("kueken7_rgba_dxt3_unorm.dds")));
			GLI_ASSERT(!TextureSrc.empty());

			gli::texture2d TextureDst = gli::convert(TextureSrc, gli::FORMAT_RGBA8_UNORM_PACK8);
			gli::save_dds(TextureDst, "kueken7_rgba_dxt3_unorm_decompressed_a.dds");

			gli::texture2d TextureDecompressed(gli::load("kueken7_rgba_dxt3_unorm_decompressed_a.dds"));
			Error += TextureDecompressed == TextureDst ? 0 : 1;

			gli::texture2d TextureBlack(gli::duplicate(TextureDecompressed));
			TextureBlack.clear(glm::u8vec4(0, 0, 0, 255));
			Error += TextureDecompressed != TextureBlack ? 0 : 1;
		}

		{
			gli::texture2d TextureCompressed(gli::load(path("kueken7_rgba_dxt3_unorm.dds")));
			GLI_ASSERT(!TextureCompressed.empty());

			gli::texture2d TextureDecompressed(gli::load(path("kueken7_rgba_dxt3_unorm_decompressed.dds")));
			GLI_ASSERT(!TextureDecompressed.empty());

			GLI_ASSERT(TextureCompressed.extent() == TextureDecompressed.extent());
			GLI_ASSERT(TextureCompressed.levels() == TextureDecompressed.levels());

			gli::texture2d TextureLocalDecompressed(TextureDecompressed.format(), TextureDecompressed.extent(), TextureDecompressed.levels(), TextureDecompressed.swizzles());

			GLI_ASSERT(sizeof(gli::detail::dxt3_block) == gli::block_size(gli::FORMAT_RGBA_DXT3_UNORM_BLOCK16));

			// decompress
			gli::extent2d BlockExtent;
			{
				gli::extent3d TempExtent = gli::block_extent(gli::FORMAT_RGBA_DXT3_UNORM_BLOCK16);
				BlockExtent.x = TempExtent.x;
				BlockExtent.y = TempExtent.y;
			}

			for(size_t Level = 0; Level < TextureCompressed.levels(); ++Level)
			{
				gli::extent2d TexelCoord;
				gli::extent2d BlockCoord;
				gli::extent2d LevelExtent = TextureCompressed.extent(Level);
				gli::extent2d LevelExtentInBlocks = glm::max(gli::extent2d(1, 1), LevelExtent / BlockExtent);
				for(BlockCoord.y = 0, TexelCoord.y = 0; BlockCoord.y < LevelExtentInBlocks.y; ++BlockCoord.y, TexelCoord.y += BlockExtent.y)
				{
					for(BlockCoord.x = 0, TexelCoord.x = 0; BlockCoord.x < LevelExtentInBlocks.x; ++BlockCoord.x, TexelCoord.x += BlockExtent.x)
					{
						const gli::detail::dxt3_block *DXT3Block = TextureCompressed.data<gli::detail::dxt3_block>(0, 0, Level) + (BlockCoord.y * LevelExtentInBlocks.x + BlockCoord.x);
						const gli::detail::texel_block4x4 DecompressedBlock = gli::detail::decompress_dxt3_block(*DXT3Block);

						gli::extent2d DecompressedBlockCoord;
						for(DecompressedBlockCoord.y = 0; DecompressedBlockCoord.y < glm::min(4, LevelExtent.y); ++DecompressedBlockCoord.y)
						{
							for(DecompressedBlockCoord.x = 0; DecompressedBlockCoord.x < glm::min(4, LevelExtent.x); ++DecompressedBlockCoord.x)
							{
								TextureLocalDecompressed.store(TexelCoord + DecompressedBlockCoord, Level, glm::u8vec4(glm::round(DecompressedBlock.Texel[DecompressedBlockCoord.y][DecompressedBlockCoord.x] * 255.0f)));
							}
						}
					}
				}
			}

			Error += (TextureDecompressed == TextureLocalDecompressed) ? 0 : 1;

			// Test converting through the convertFunc interface
			// sampling at the corners of each level
			for(int Level = 0; Level < TextureDecompressed.levels(); ++Level)
			{
				gli::extent2d TexelCoord;
				gli::extent2d LevelExtent = TextureDecompressed.extent(Level);
				for(TexelCoord.y = 0; TexelCoord.y < LevelExtent.y; TexelCoord.y += glm::max(1, LevelExtent.y - 1))
				{
					for(TexelCoord.x = 0; TexelCoord.x < LevelExtent.x; TexelCoord.x += glm::max(1, LevelExtent.x - 1))
					{
						glm::u8vec4 ColorFromCompressed = glm::u8vec4(glm::round(gli::detail::convertFunc<gli::texture2d, float, 4, std::uint8_t, glm::defaultp, gli::detail::CONVERT_MODE_DXT3UNORM, true>::fetch(TextureCompressed, TexelCoord, 0, 0, Level) * 255.0f));
						glm::u8vec4 ColorFromDecompressed = TextureDecompressed.load<glm::u8vec4>(TexelCoord, Level);

						Error += (ColorFromCompressed == ColorFromDecompressed) ? 0 : 1;
					}
				}
			}
		}

		return Error;
	}
}//namespace rgba_dxt3unorm

namespace rgba_dxt5unorm
{
	int test()
	{
		int Error = 0;

		{
			gli::texture2d TextureSrc(gli::load_dds(path("kueken7_rgba_dxt5_unorm.dds")));
			GLI_ASSERT(!TextureSrc.empty());

			gli::texture2d TextureDst = gli::convert(TextureSrc, gli::FORMAT_RGBA8_UNORM_PACK8);
			gli::save_dds(TextureDst, "kueken7_rgba_dxt5_unorm_decompressed_a.dds");

			gli::texture2d TextureDecompressed(gli::load("kueken7_rgba_dxt5_unorm_decompressed_a.dds"));
			Error += TextureDecompressed == TextureDst ? 0 : 1;

			gli::texture2d TextureBlack(gli::duplicate(TextureDecompressed));
			TextureBlack.clear(glm::u8vec4(0, 0, 0, 255));
			Error += TextureDecompressed != TextureBlack ? 0 : 1;
		}

		{
			gli::texture2d TextureCompressed(gli::load(path("kueken7_rgba_dxt5_unorm.dds")));
			GLI_ASSERT(!TextureCompressed.empty());

			gli::texture2d TextureDecompressed(gli::load(path("kueken7_rgba_dxt5_unorm_decompressed.dds")));
			GLI_ASSERT(!TextureDecompressed.empty());

			GLI_ASSERT(TextureCompressed.extent() == TextureDecompressed.extent());
			GLI_ASSERT(TextureCompressed.levels() == TextureDecompressed.levels());

			gli::texture2d TextureLocalDecompressed(TextureDecompressed.format(), TextureDecompressed.extent(), TextureDecompressed.levels(), TextureDecompressed.swizzles());

			GLI_ASSERT(sizeof(gli::detail::dxt5_block) == gli::block_size(gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16));

			// decompress
			gli::extent2d BlockExtent;
			{
				gli::extent3d TempExtent = gli::block_extent(gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16);
				BlockExtent.x = TempExtent.x;
				BlockExtent.y = TempExtent.y;
			}

			for(size_t Level = 0; Level < TextureCompressed.levels(); ++Level)
			{
				gli::extent2d TexelCoord;
				gli::extent2d BlockCoord;
				gli::extent2d LevelExtent = TextureCompressed.extent(Level);
				gli::extent2d LevelExtentInBlocks = glm::max(gli::extent2d(1, 1), LevelExtent / BlockExtent);
				for(BlockCoord.y = 0, TexelCoord.y = 0; BlockCoord.y < LevelExtentInBlocks.y; ++BlockCoord.y, TexelCoord.y += BlockExtent.y)
				{
					for(BlockCoord.x = 0, TexelCoord.x = 0; BlockCoord.x < LevelExtentInBlocks.x; ++BlockCoord.x, TexelCoord.x += BlockExtent.x)
					{
						const gli::detail::dxt5_block *DXT5Block = TextureCompressed.data<gli::detail::dxt5_block>(0, 0, Level) + (BlockCoord.y * LevelExtentInBlocks.x + BlockCoord.x);
						const gli::detail::texel_block4x4 DecompressedBlock = gli::detail::decompress_dxt5_block(*DXT5Block);

						gli::extent2d DecompressedBlockCoord;
						for(DecompressedBlockCoord.y = 0; DecompressedBlockCoord.y < glm::min(4, LevelExtent.y); ++DecompressedBlockCoord.y)
						{
							for(DecompressedBlockCoord.x = 0; DecompressedBlockCoord.x < glm::min(4, LevelExtent.x); ++DecompressedBlockCoord.x)
							{
								TextureLocalDecompressed.store(TexelCoord + DecompressedBlockCoord, Level, glm::u8vec4(glm::round(DecompressedBlock.Texel[DecompressedBlockCoord.y][DecompressedBlockCoord.x] * 255.0f)));
							}
						}
					}
				}
			}

			Error += (TextureDecompressed == TextureLocalDecompressed) ? 0 : 1;

			// Test converting through the convertFunc interface
			// sampling at the corners of each level
			for(int Level = 0; Level < TextureDecompressed.levels(); ++Level)
			{
				gli::extent2d TexelCoord;
				gli::extent2d LevelExtent = TextureDecompressed.extent(Level);
				for(TexelCoord.y = 0; TexelCoord.y < LevelExtent.y; TexelCoord.y += glm::max(1, LevelExtent.y - 1))
				{
					for(TexelCoord.x = 0; TexelCoord.x < LevelExtent.x; TexelCoord.x += glm::max(1, LevelExtent.x - 1))
					{
						glm::u8vec4 ColorFromCompressed = glm::u8vec4(glm::round(gli::detail::convertFunc<gli::texture2d, float, 4, std::uint8_t, glm::defaultp, gli::detail::CONVERT_MODE_DXT5UNORM, true>::fetch(TextureCompressed, TexelCoord, 0, 0, Level) * 255.0f));
						glm::u8vec4 ColorFromDecompressed = TextureDecompressed.load<glm::u8vec4>(TexelCoord, Level);

						Error += (ColorFromCompressed == ColorFromDecompressed) ? 0 : 1;
					}
				}
			}
		}

		return Error;
	}
}//namespace rgba_dxt5unorm

namespace r_bc4unorm
{
	int test()
	{
		int Error = 0;

		{
			gli::texture2d TextureSrc(gli::load_dds(path("kueken7_r_ati1n_unorm.dds")));
			GLI_ASSERT(!TextureSrc.empty());

			gli::texture2d TextureDst = gli::convert(TextureSrc, gli::FORMAT_R8_UNORM_PACK8);
			gli::save_dds(TextureDst, "kueken7_r_ati1n_unorm_decompressed.dds");

			gli::texture2d TextureDecompressed(gli::load("kueken7_r_ati1n_unorm_decompressed.dds"));
			Error += TextureDecompressed == TextureDst ? 0 : 1;

			gli::texture2d TextureBlack(gli::duplicate(TextureDecompressed));
			TextureBlack.clear(glm::u8vec1(0));
			Error += TextureDecompressed != TextureBlack ? 0 : 1;
		}

		{
			gli::texture2d TextureCompressed(gli::load(path("kueken7_r_ati1n_unorm.dds")));
			GLI_ASSERT(!TextureCompressed.empty());

			gli::texture2d TextureDecompressed(gli::load(path("kueken7_r_ati1n_unorm_decompressed.dds")));
			GLI_ASSERT(!TextureDecompressed.empty());

			GLI_ASSERT(TextureCompressed.extent() == TextureDecompressed.extent());
			GLI_ASSERT(TextureCompressed.levels() == TextureDecompressed.levels());

			gli::texture2d TextureLocalDecompressed(TextureDecompressed.format(), TextureDecompressed.extent(), TextureDecompressed.levels(), TextureDecompressed.swizzles());

			GLI_ASSERT(sizeof(gli::detail::bc4_block) == gli::block_size(gli::FORMAT_R_ATI1N_UNORM_BLOCK8));

			// decompress
			gli::extent2d BlockExtent;
			{
				gli::extent3d TempExtent = gli::block_extent(gli::FORMAT_R_ATI1N_UNORM_BLOCK8);
				BlockExtent.x = TempExtent.x;
				BlockExtent.y = TempExtent.y;
			}

			for(size_t Level = 0; Level < TextureCompressed.levels(); ++Level)
			{
				gli::extent2d TexelCoord;
				gli::extent2d BlockCoord;
				gli::extent2d LevelExtent = TextureCompressed.extent(Level);
				gli::extent2d LevelExtentInBlocks = glm::max(gli::extent2d(1, 1), LevelExtent / BlockExtent);
				for(BlockCoord.y = 0, TexelCoord.y = 0; BlockCoord.y < LevelExtentInBlocks.y; ++BlockCoord.y, TexelCoord.y += BlockExtent.y)
				{
					for(BlockCoord.x = 0, TexelCoord.x = 0; BlockCoord.x < LevelExtentInBlocks.x; ++BlockCoord.x, TexelCoord.x += BlockExtent.x)
					{
						const gli::detail::bc4_block *BC4Block = TextureCompressed.data<gli::detail::bc4_block>(0, 0, Level) + (BlockCoord.y * LevelExtentInBlocks.x + BlockCoord.x);
						const gli::detail::texel_block4x4 DecompressedBlock = gli::detail::decompress_bc4unorm_block(*BC4Block);

						gli::extent2d DecompressedBlockCoord;
						for(DecompressedBlockCoord.y = 0; DecompressedBlockCoord.y < glm::min(4, LevelExtent.y); ++DecompressedBlockCoord.y)
						{
							for(DecompressedBlockCoord.x = 0; DecompressedBlockCoord.x < glm::min(4, LevelExtent.x); ++DecompressedBlockCoord.x)
							{
								glm::u8vec4 rgbaTexel(glm::round(DecompressedBlock.Texel[DecompressedBlockCoord.y][DecompressedBlockCoord.x] * 255.0f));							
								TextureLocalDecompressed.store(TexelCoord + DecompressedBlockCoord, Level, rgbaTexel.r);
							}
						}
					}
				}
			}

			Error += (TextureDecompressed == TextureLocalDecompressed) ? 0 : 1;

			// Test converting through the convertFunc interface
			// sampling at the corners of each level
			for(int Level = 0; Level < TextureDecompressed.levels(); ++Level)
			{
				gli::extent2d TexelCoord;
				gli::extent2d LevelExtent = TextureDecompressed.extent(Level);
				for(TexelCoord.y = 0; TexelCoord.y < LevelExtent.y; TexelCoord.y += glm::max(1, LevelExtent.y - 1))
				{
					for(TexelCoord.x = 0; TexelCoord.x < LevelExtent.x; TexelCoord.x += glm::max(1, LevelExtent.x - 1))
					{
						glm::u8vec4 ColorFromCompressed = glm::u8vec4(glm::round(gli::detail::convertFunc<gli::texture2d, float, 4, std::uint8_t, glm::defaultp, gli::detail::CONVERT_MODE_BC4UNORM, true>::fetch(TextureCompressed, TexelCoord, 0, 0, Level) * 255.0f));
						glm::u8 ColorFromDecompressed = TextureDecompressed.load<glm::u8>(TexelCoord, Level);

						Error += (ColorFromCompressed.r == ColorFromDecompressed) ? 0 : 1;
					}
				}
			}
		}

		return Error;
	}
}//namespace r_bc4unorm

namespace rg_bc5unorm
{
	int test()
	{
		int Error = 0;

		{
			gli::texture2d TextureSrc(gli::load_dds(path("kueken7_rg_ati2n_unorm.dds")));
			GLI_ASSERT(!TextureSrc.empty());

			gli::texture2d TextureDst = gli::convert(TextureSrc, gli::FORMAT_RG8_UNORM_PACK8);
			gli::save_dds(TextureDst, "kueken7_rg_ati2n_unorm_decompressed.dds");

			gli::texture2d TextureDecompressed(gli::load("kueken7_rg_ati2n_unorm_decompressed.dds"));
			Error += TextureDecompressed == TextureDst ? 0 : 1;

			gli::texture2d TextureBlack(gli::duplicate(TextureDecompressed));
			TextureBlack.clear(glm::u8vec2(0, 0));
			Error += TextureDecompressed != TextureBlack ? 0 : 1;
		}

		{
			gli::texture2d TextureCompressed(gli::load(path("kueken7_rg_ati2n_unorm.dds")));
			GLI_ASSERT(!TextureCompressed.empty());

			gli::texture2d TextureDecompressed(gli::load(path("kueken7_rg_ati2n_unorm_decompressed.dds")));
			GLI_ASSERT(!TextureDecompressed.empty());

			GLI_ASSERT(TextureCompressed.extent() == TextureDecompressed.extent());
			GLI_ASSERT(TextureCompressed.levels() == TextureDecompressed.levels());

			gli::texture2d TextureLocalDecompressed(TextureDecompressed.format(), TextureDecompressed.extent(), TextureDecompressed.levels(), TextureDecompressed.swizzles());

			GLI_ASSERT(sizeof(gli::detail::bc5_block) == gli::block_size(gli::FORMAT_RG_ATI2N_UNORM_BLOCK16));

			// decompress
			gli::extent2d BlockExtent;
			{
				gli::extent3d TempExtent = gli::block_extent(gli::FORMAT_RG_ATI2N_UNORM_BLOCK16);
				BlockExtent.x = TempExtent.x;
				BlockExtent.y = TempExtent.y;
			}

			uint32_t offByOne = 0;
			uint32_t offByAlot = 0;
			uint32_t onPoint = 0;

			for(size_t Level = 0; Level < TextureCompressed.levels(); ++Level)
			{
				gli::extent2d TexelCoord;
				gli::extent2d BlockCoord;
				gli::extent2d LevelExtent = TextureCompressed.extent(Level);
				gli::extent2d LevelExtentInBlocks = glm::max(gli::extent2d(1, 1), LevelExtent / BlockExtent);
				for(BlockCoord.y = 0, TexelCoord.y = 0; BlockCoord.y < LevelExtentInBlocks.y; ++BlockCoord.y, TexelCoord.y += BlockExtent.y)
				{
					for(BlockCoord.x = 0, TexelCoord.x = 0; BlockCoord.x < LevelExtentInBlocks.x; ++BlockCoord.x, TexelCoord.x += BlockExtent.x)
					{
						const gli::detail::bc5_block *BC5Block = TextureCompressed.data<gli::detail::bc5_block>(0, 0, Level) + (BlockCoord.y * LevelExtentInBlocks.x + BlockCoord.x);
						const gli::detail::texel_block4x4 DecompressedBlock = gli::detail::decompress_bc5unorm_block(*BC5Block);

						gli::extent2d DecompressedBlockCoord;
						for(DecompressedBlockCoord.y = 0; DecompressedBlockCoord.y < glm::min(4, LevelExtent.y); ++DecompressedBlockCoord.y)
						{
							for(DecompressedBlockCoord.x = 0; DecompressedBlockCoord.x < glm::min(4, LevelExtent.x); ++DecompressedBlockCoord.x)
							{
								glm::u8vec4 rgbaTexel(glm::round(DecompressedBlock.Texel[DecompressedBlockCoord.y][DecompressedBlockCoord.x] * 255.0f));
							
								glm::u8vec2 decompressed = TextureDecompressed.load<glm::u8vec2>(TexelCoord + DecompressedBlockCoord, Level);

								if(glm::xy(rgbaTexel) == decompressed)
								{
									++onPoint;
								} else if(glm::abs((int32_t)rgbaTexel.r - (int32_t)decompressed.r) > 1 || glm::abs((int32_t)rgbaTexel.g - (int32_t)decompressed.g) > 1)
								{
									++offByAlot;
								} else
								{
									++offByOne;
								}

								TextureLocalDecompressed.store(TexelCoord + DecompressedBlockCoord, Level, glm::xy(rgbaTexel));
							}
						}
					}
				}
			}

			Error += (TextureDecompressed == TextureLocalDecompressed) ? 0 : 1;

			// Test converting through the convertFunc interface
			// sampling at the corners of each level
			for(int Level = 0; Level < TextureDecompressed.levels(); ++Level)
			{
				gli::extent2d TexelCoord;
				gli::extent2d LevelExtent = TextureDecompressed.extent(Level);
				for(TexelCoord.y = 0; TexelCoord.y < LevelExtent.y; TexelCoord.y += glm::max(1, LevelExtent.y - 1))
				{
					for(TexelCoord.x = 0; TexelCoord.x < LevelExtent.x; TexelCoord.x += glm::max(1, LevelExtent.x - 1))
					{
						glm::u8vec4 ColorFromCompressed = glm::u8vec4(glm::round(gli::detail::convertFunc<gli::texture2d, float, 4, std::uint8_t, glm::defaultp, gli::detail::CONVERT_MODE_BC5UNORM, true>::fetch(TextureCompressed, TexelCoord, 0, 0, Level) * 255.0f));
						glm::u8vec2 ColorFromDecompressed = TextureDecompressed.load<glm::u8vec2>(TexelCoord, Level);

						Error += (glm::xy(ColorFromCompressed) == ColorFromDecompressed) ? 0 : 1;
					}
				}
			}
		}

		return Error;
	}
}//namespace rg_bc5unorm

///////////////////////////////////////
// Behavioural coverage of the normalised integer <-> float conversions.
//
// Each test drives the public gli::convert entry point and observes the final
// stored texel (load<...>), so the assertions cover the complete conversion
// path rather than a single intermediate sample.
///////////////////////////////////////

namespace convert_norm_unsigned_to_float
{
	// An unsigned normalised format is read back as code / Max: the endpoint
	// codes must be exactly 0.0 and 1.0 and every other code must match the
	// expected ratio, not just one representative mid value.
	template <typename IntegerType, typename VecType>
	int test(gli::format Format, unsigned int MaxCode)
	{
		int Error = 0;

		gli::texture2d Source(Format, gli::texture2d::extent_type(6), 1);

		unsigned int const Codes[6] =
		{
			0u,
			1u,
			MaxCode / 4u,
			MaxCode / 2u,
			MaxCode - 1u,
			MaxCode
		};

		for(int i = 0; i < 6; ++i)
			Source.store(gli::texture2d::extent_type(i, 0), 0, VecType(static_cast<IntegerType>(Codes[i])));

		gli::texture2d Converted = gli::convert(Source, gli::FORMAT_R32_SFLOAT_PACK32);
		GLI_ASSERT(!Converted.empty());

		for(int i = 0; i < 6; ++i)
		{
			float const Value = Converted.load<glm::vec1>(gli::texture2d::extent_type(i, 0), 0).x;
			float const Expected = static_cast<float>(Codes[i]) / static_cast<float>(MaxCode);

			// The read back value must stay inside [0, 1] and equal the ratio.
			Error += (Value >= 0.0f) && (Value <= 1.0f) ? 0 : 1;
			Error += glm::epsilonEqual(Value, Expected, static_cast<float>(1.0 / static_cast<double>(MaxCode))) ? 0 : 1;
		}

		return Error;
	}

	int test()
	{
		int Error = 0;

		Error += test<glm::u8, glm::u8vec1>(gli::FORMAT_R8_UNORM_PACK8, 255u);
		Error += test<glm::u16, glm::u16vec1>(gli::FORMAT_R16_UNORM_PACK16, 65535u);

		return Error;
	}
}//namespace convert_norm_unsigned_to_float

namespace convert_norm_signed_to_float
{
	// A signed normalised format maps its asymmetric code range onto [-1, 1]:
	//   normalized = (code - Min) / (Max - Min) * 2 - 1
	// The minimum code is exactly -1 and the maximum exactly +1; zero lies
	// between two codes because the range has an odd number of steps.
	template <typename IntegerType, typename VecType>
	int test(gli::format Format, int MinCode, int MaxCode)
	{
		int Error = 0;

		gli::texture2d Source(Format, gli::texture2d::extent_type(7), 1);

		int const Codes[7] =
		{
			MinCode,
			MinCode + 1,
			-1,
			0,
			1,
			MaxCode - 1,
			MaxCode
		};

		for(int i = 0; i < 7; ++i)
			Source.store(gli::texture2d::extent_type(i, 0), 0, VecType(static_cast<IntegerType>(Codes[i])));

		gli::texture2d Converted = gli::convert(Source, gli::FORMAT_R32_SFLOAT_PACK32);
		GLI_ASSERT(!Converted.empty());

		float const Min = static_cast<float>(MinCode);
		float const Max = static_cast<float>(MaxCode);

		for(int i = 0; i < 7; ++i)
		{
			float const Value = Converted.load<glm::vec1>(gli::texture2d::extent_type(i, 0), 0).x;
			float const Expected = ((static_cast<float>(Codes[i]) - Min) / (Max - Min)) * 2.0f - 1.0f;

			Error += (Value >= -1.0f) && (Value <= 1.0f) ? 0 : 1;
			Error += glm::epsilonEqual(Value, Expected, static_cast<float>(2.0 / static_cast<double>(Max - Min))) ? 0 : 1;
		}

		return Error;
	}

	int test()
	{
		int Error = 0;

		Error += test<glm::i8, glm::i8vec1>(gli::FORMAT_R8_SNORM_PACK8, -128, 127);
		Error += test<glm::i16, glm::i16vec1>(gli::FORMAT_R16_SNORM_PACK16, -32768, 32767);

		return Error;
	}
}//namespace convert_norm_signed_to_float

namespace convert_float_to_norm
{
	// Clamp a float back to an unsigned code. Unsigned normalised formats keep
	// the historical compScale behaviour (multiply then truncate), so 0.5 maps
	// onto Max / 2. The reference is spelled out here so the test cannot simply
	// mirror whatever value the library happens to produce.
	unsigned int reference_unsigned(float Value, unsigned int MaxCode)
	{
		if(Value != Value)              // NaN saturates to the neutral code
			return 0u;
		Value = glm::clamp(Value, 0.0f, 1.0f);
		double const Scaled = static_cast<double>(Value) * static_cast<double>(MaxCode);
		return static_cast<unsigned int>(std::trunc(Scaled));
	}

	int reference_signed(float Value, int MinCode, int MaxCode)
	{
		if(Value != Value)              // NaN saturates to the neutral code
			return 0;
		Value = glm::clamp(Value, -1.0f, 1.0f);
		double const Span = static_cast<double>(MaxCode) - static_cast<double>(MinCode);
		double const Scaled = (static_cast<double>(Value) + 1.0) * 0.5 * Span + static_cast<double>(MinCode);
		// glm::round rounds half away from zero, so 0.0 lands on the code below
		// the midpoint (signed normalised ranges cannot represent 0.0 exactly).
		double const Lo = std::floor(Scaled);
		double const Fraction = Scaled - Lo;
		if(Fraction < 0.5)
			return static_cast<int>(Lo);
		if(Fraction > 0.5)
			return static_cast<int>(Lo + 1.0);
		return static_cast<int>(Scaled >= 0.0 ? Lo + 1.0 : Lo);
	}

	// float -> unsigned normalised: negatives clamp to 0, out of range
	// saturates, scaling truncates and NaN maps to 0 (no wraparound).
	template <typename IntegerType, typename VecType>
	int test_unsigned(gli::format Format, unsigned int MaxCode)
	{
		int Error = 0;

		float const Input[10] =
		{
			0.0f, 1.0f, 0.5f, 1.0f / 255.0f, 2.0f / 255.0f,
			-0.5f, -1.0f, 2.0f,
			std::numeric_limits<float>::quiet_NaN(),
			std::numeric_limits<float>::infinity()
		};

		gli::texture2d Source(gli::FORMAT_R32_SFLOAT_PACK32, gli::texture2d::extent_type(10), 1);
		for(int i = 0; i < 10; ++i)
			Source.store(gli::texture2d::extent_type(i, 0), 0, glm::vec1(Input[i]));

		gli::texture2d Converted = gli::convert(Source, Format);

		for(int i = 0; i < 10; ++i)
		{
			unsigned int const Value = static_cast<unsigned int>(
				Converted.load<VecType>(gli::texture2d::extent_type(i, 0), 0).x);
			unsigned int const Expected = reference_unsigned(Input[i], MaxCode);

			// Never outside the representable range.
			Error += Value <= MaxCode ? 0 : 1;
			Error += Value == Expected ? 0 : 1;
		}

		// Negative infinity saturates to 0 without wrapping around.
		gli::texture2d NegativeInfinity(gli::FORMAT_R32_SFLOAT_PACK32, gli::texture2d::extent_type(1), 1);
		NegativeInfinity.store(gli::texture2d::extent_type(0), 0, glm::vec1(-std::numeric_limits<float>::infinity()));
		gli::texture2d ConvertedNegativeInfinity = gli::convert(NegativeInfinity, Format);
		unsigned int const NegativeInfinityValue = static_cast<unsigned int>(
			ConvertedNegativeInfinity.load<VecType>(gli::texture2d::extent_type(0), 0).x);
		Error += NegativeInfinityValue == 0u ? 0 : 1;

		return Error;
	}

	// float -> signed normalised: negatives map onto the lower half of the
	// code range instead of wrapping, and NaN maps to the neutral code.
	template <typename IntegerType, typename VecType>
	int test_signed(gli::format Format, int MinCode, int MaxCode)
	{
		int Error = 0;

		float const Input[10] =
		{
			0.0f, 1.0f, 0.5f, -0.5f, -1.0f,
			2.0f, -2.0f,
			std::numeric_limits<float>::quiet_NaN(),
			std::numeric_limits<float>::infinity(),
			-std::numeric_limits<float>::infinity()
		};

		gli::texture2d Source(gli::FORMAT_R32_SFLOAT_PACK32, gli::texture2d::extent_type(10), 1);
		for(int i = 0; i < 10; ++i)
			Source.store(gli::texture2d::extent_type(i, 0), 0, glm::vec1(Input[i]));

		gli::texture2d Converted = gli::convert(Source, Format);

		for(int i = 0; i < 10; ++i)
		{
			int const Value = static_cast<int>(
				Converted.load<VecType>(gli::texture2d::extent_type(i, 0), 0).x);
			int const Expected = reference_signed(Input[i], MinCode, MaxCode);

			Error += (Value >= MinCode) && (Value <= MaxCode) ? 0 : 1;
			Error += Value == Expected ? 0 : 1;
		}

		return Error;
	}

	int test()
	{
		int Error = 0;

		Error += test_unsigned<glm::u8, glm::u8vec1>(gli::FORMAT_R8_UNORM_PACK8, 255u);
		Error += test_unsigned<glm::u16, glm::u16vec1>(gli::FORMAT_R16_UNORM_PACK16, 65535u);

		Error += test_signed<glm::i8, glm::i8vec1>(gli::FORMAT_R8_SNORM_PACK8, -128, 127);
		Error += test_signed<glm::i16, glm::i16vec1>(gli::FORMAT_R16_SNORM_PACK16, -32768, 32767);

		return Error;
	}
}//namespace convert_float_to_norm

namespace convert_norm_roundtrip
{
	// Integer -> float -> integer must reproduce every representable code, so
	// the boundaries (min, min + 1, 0, max - 1, max) and a dense sweep survive
	// the intermediate float representation unchanged.

	// Accumulates the codes to exercise so the expected values are independent
	// of the texture (a widening conversion inserts default channels that must
	// never be read back as if they were recovered samples).
	std::vector<int> unsigned_sweep(unsigned int MaxCode)
	{
		std::vector<int> Codes;
		unsigned int const SweepCount = MaxCode < 4096u ? MaxCode + 1u : 1024u;
		unsigned int const Step = MaxCode < 4096u ? 1u : (MaxCode / SweepCount);

		for(unsigned int i = 0; i < SweepCount; ++i)
			Codes.push_back(static_cast<int>(i * Step));

		// The maximum endpoint is always covered even when stepping.
		Codes.push_back(static_cast<int>(MaxCode));
		return Codes;
	}

	std::vector<int> signed_sweep(int MinCode, int MaxCode)
	{
		std::vector<int> Codes;
		Codes.push_back(MinCode);
		Codes.push_back(MinCode + 1);
		Codes.push_back(-1);
		Codes.push_back(0);
		Codes.push_back(1);
		Codes.push_back(MaxCode - 1);
		Codes.push_back(MaxCode);

		int const Count = (MaxCode - MinCode) + 1;
		int const Step = Count <= 4096 ? 1 : (Count / 4096);
		for(int Code = MinCode + 2; Code < MaxCode - 1; Code += Step)
			Codes.push_back(Code);

		return Codes;
	}

	template <typename IntegerType, typename VecType>
	int verify(gli::format Format, std::vector<int> const & Codes)
	{
		int Error = 0;

		// Lay the codes out in a square grid to keep every row small.
		int const Width = 256;
		gli::texture2d Source(Format, gli::texture2d::extent_type(
			Width, static_cast<int>((Codes.size() + Width - 1) / Width)), 1);

		for(std::size_t i = 0; i < Codes.size(); ++i)
			Source.store(gli::texture2d::extent_type(static_cast<int>(i % Width), static_cast<int>(i / Width)), 0,
				VecType(static_cast<IntegerType>(Codes[i])));

		gli::texture2d Float = gli::convert(Source, gli::FORMAT_R32_SFLOAT_PACK32);
		gli::texture2d RoundTrip = gli::convert(Float, Format);
		GLI_ASSERT(!RoundTrip.empty());

		for(std::size_t i = 0; i < Codes.size(); ++i)
		{
			int const Recovered = static_cast<int>(RoundTrip.load<VecType>(gli::texture2d::extent_type(
				static_cast<int>(i % Width), static_cast<int>(i / Width)), 0).x);
			Error += Recovered == Codes[i] ? 0 : 1;
		}

		return Error;
	}

	// Every 16-bit code, not just a sample, must survive the float round trip.
	std::vector<int> full_unsigned_sweep(unsigned int MaxCode)
	{
		std::vector<int> Codes;
		Codes.reserve(MaxCode + 1u);
		for(unsigned int i = 0; i <= MaxCode; ++i)
			Codes.push_back(static_cast<int>(i));
		return Codes;
	}

	std::vector<int> full_signed_sweep(int MinCode, int MaxCode)
	{
		std::vector<int> Codes;
		Codes.reserve(static_cast<std::size_t>(MaxCode - MinCode) + 1u);
		for(int Code = MinCode; Code <= MaxCode; ++Code)
			Codes.push_back(Code);
		return Codes;
	}

	int test()
	{
		int Error = 0;

		Error += verify<glm::u8, glm::u8vec1>(gli::FORMAT_R8_UNORM_PACK8, unsigned_sweep(255u));
		Error += verify<glm::u16, glm::u16vec1>(gli::FORMAT_R16_UNORM_PACK16, full_unsigned_sweep(65535u));

		Error += verify<glm::i8, glm::i8vec1>(gli::FORMAT_R8_SNORM_PACK8, signed_sweep(-128, 127));
		Error += verify<glm::i16, glm::i16vec1>(gli::FORMAT_R16_SNORM_PACK16, full_signed_sweep(-32768, 32767));

		return Error;
	}
}//namespace convert_norm_roundtrip

namespace convert_norm_channel_default
{
	// Changing the channel count must fill the extra channels with the
	// normalised defaults (0 for RGB, 1 for A) and, when narrowing, keep only
	// the leading channels. Both the integer storage and the float view of the
	// defaults are checked.
	int test()
	{
		int Error = 0;

		// Unsigned 8-bit: R8 = 192 widens to RG8 / RGB8 / RGBA8.
		{
			gli::texture2d Source(gli::FORMAT_R8_UNORM_PACK8, gli::texture2d::extent_type(1), 1);
			Source.store(gli::texture2d::extent_type(0), 0, glm::u8vec1(192));

			gli::texture2d RG8 = gli::convert(Source, gli::FORMAT_RG8_UNORM_PACK8);
			glm::u8vec2 const T2 = RG8.load<glm::u8vec2>(gli::texture2d::extent_type(0), 0);
			Error += T2.x == 192 ? 0 : 1;
			Error += T2.y == 0 ? 0 : 1;

			gli::texture2d RGB8 = gli::convert(Source, gli::FORMAT_RGB8_UNORM_PACK8);
			glm::u8vec3 const T3 = RGB8.load<glm::u8vec3>(gli::texture2d::extent_type(0), 0);
			Error += T3.x == 192 ? 0 : 1;
			Error += T3.y == 0 ? 0 : 1;
			Error += T3.z == 0 ? 0 : 1;

			gli::texture2d RGBA8 = gli::convert(Source, gli::FORMAT_RGBA8_UNORM_PACK8);
			glm::u8vec4 const T4 = RGBA8.load<glm::u8vec4>(gli::texture2d::extent_type(0), 0);
			Error += T4.x == 192 ? 0 : 1;
			Error += T4.y == 0 ? 0 : 1;
			Error += T4.z == 0 ? 0 : 1;
			Error += T4.w == 255 ? 0 : 1;

			// Same defaults observed through the float view: G, B are 0 and A is 1.
			gli::texture2d RGBA32F = gli::convert(Source, gli::FORMAT_RGBA32_SFLOAT_PACK32);
			glm::vec4 const F4 = RGBA32F.load<glm::vec4>(gli::texture2d::extent_type(0), 0);
			Error += glm::epsilonEqual(F4.x, 192.0f / 255.0f, 1.0f / 255.0f) ? 0 : 1;
			Error += F4.y == 0.0f ? 0 : 1;
			Error += F4.z == 0.0f ? 0 : 1;
			Error += F4.w == 1.0f ? 0 : 1;
		}

		// Unsigned 16-bit defaults: alpha widens to 65535, not 255.
		{
			gli::texture2d Source(gli::FORMAT_R16_UNORM_PACK16, gli::texture2d::extent_type(1), 1);
			Source.store(gli::texture2d::extent_type(0), 0, glm::u16vec1(0x7777));

			gli::texture2d RGBA16 = gli::convert(Source, gli::FORMAT_RGBA16_UNORM_PACK16);
			glm::u16vec4 const T4 = RGBA16.load<glm::u16vec4>(gli::texture2d::extent_type(0), 0);
			Error += T4.x == 0x7777 ? 0 : 1;
			Error += T4.y == 0 ? 0 : 1;
			Error += T4.z == 0 ? 0 : 1;
			Error += T4.w == 65535 ? 0 : 1;
		}

		// Signed defaults: the float default 0 is a normalised value. Invert
		// compNormalize and the neutral float 0 lands on the lower half of the
		// signed range (-1 for 8-bit), while the alpha default 1 maps to Max.
		{
			gli::texture2d Source(gli::FORMAT_R8_SNORM_PACK8, gli::texture2d::extent_type(1), 1);
			Source.store(gli::texture2d::extent_type(0), 0, glm::i8vec1(-128));

			gli::texture2d RGBA8 = gli::convert(Source, gli::FORMAT_RGBA8_SNORM_PACK8);
			glm::i8vec4 const T4 = RGBA8.load<glm::i8vec4>(gli::texture2d::extent_type(0), 0);
			Error += T4.x == -128 ? 0 : 1;
			Error += T4.y == -1 ? 0 : 1;
			Error += T4.z == -1 ? 0 : 1;
			Error += T4.w == 127 ? 0 : 1;

			// The same defaults visible through the float view are exactly 0 and 1.
			gli::texture2d RGBA32F = gli::convert(Source, gli::FORMAT_RGBA32_SFLOAT_PACK32);
			glm::vec4 const F4 = RGBA32F.load<glm::vec4>(gli::texture2d::extent_type(0), 0);
			Error += F4.y == 0.0f ? 0 : 1;
			Error += F4.z == 0.0f ? 0 : 1;
			Error += F4.w == 1.0f ? 0 : 1;
		}

		// Narrowing keeps only the leading channels.
		{
			gli::texture2d Source(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(1), 1);
			Source.store(gli::texture2d::extent_type(0), 0, glm::u8vec4(64, 128, 192, 255));

			gli::texture2d R8 = gli::convert(Source, gli::FORMAT_R8_UNORM_PACK8);
			glm::u8vec1 const T1 = R8.load<glm::u8vec1>(gli::texture2d::extent_type(0), 0);
			Error += T1.x == 64 ? 0 : 1;
		}

		return Error;
	}
}//namespace convert_norm_channel_default

namespace convert_norm_quantisation_error
{
	// A dense gradient converted to a normalised integer format and back to
	// float must stay within one quantisation step of the original sample. The
	// step is 1 / Max for unsigned formats and 2 / (Max - Min) for signed ones.
	template <typename VecType>
	int test(gli::format Format, float Lower, float MaxStep)
	{
		int Error = 0;

		int const Count = 1024;
		gli::texture2d Source(gli::FORMAT_R32_SFLOAT_PACK32, gli::texture2d::extent_type(Count), 1);

		for(int i = 0; i < Count; ++i)
		{
			float const t = static_cast<float>(i) / static_cast<float>(Count - 1);
			float const Value = Lower + (1.0f - Lower) * t;
			Source.store(gli::texture2d::extent_type(i, 0), 0, glm::vec1(Value));
		}

		gli::texture2d Integer = gli::convert(Source, Format);
		gli::texture2d Float = gli::convert(Integer, gli::FORMAT_R32_SFLOAT_PACK32);

		for(int i = 0; i < Count; ++i)
		{
			float const Input = Source.load<glm::vec1>(gli::texture2d::extent_type(i, 0), 0).x;
			float const Output = Float.load<glm::vec1>(gli::texture2d::extent_type(i, 0), 0).x;

			// The reconstructed value must remain in the normalised range ...
			Error += (Output >= Lower) && (Output <= 1.0f) ? 0 : 1;
			// ... and be no further than one quantisation step from the sample.
			Error += std::fabs(Output - Input) <= MaxStep ? 0 : 1;
		}

		return Error;
	}

	int test()
	{
		int Error = 0;

		Error += test<glm::u8vec1>(gli::FORMAT_R8_UNORM_PACK8, 0.0f, 1.0f / 255.0f);
		Error += test<glm::u16vec1>(gli::FORMAT_R16_UNORM_PACK16, 0.0f, 1.0f / 65535.0f);

		Error += test<glm::i8vec1>(gli::FORMAT_R8_SNORM_PACK8, -1.0f, 2.0f / 255.0f);
		Error += test<glm::i16vec1>(gli::FORMAT_R16_SNORM_PACK16, -1.0f, 2.0f / 65535.0f);

		return Error;
	}
}//namespace convert_norm_quantisation_error

namespace load_file
{
	int test()
	{
		int Error = 0;

		gli::texture2d TextureA(gli::load(path("kueken7_rgba16_sfloat.ktx")));
		GLI_ASSERT(!TextureA.empty());

		gli::texture2d Convert = gli::convert(TextureA, gli::FORMAT_RG11B10_UFLOAT_PACK32);

		gli::save(Convert, "kueken7_rg11b10_ufloat.dds");
		gli::save(Convert, "kueken7_rg11b10_ufloat.ktx");

		gli::texture2d TextureDDS(gli::load("kueken7_rg11b10_ufloat.dds"));
		GLI_ASSERT(!TextureDDS.empty());
		gli::texture2d TextureKTX(gli::load("kueken7_rg11b10_ufloat.ktx"));
		GLI_ASSERT(!TextureKTX.empty());

		Error += TextureDDS == TextureKTX ? 0 : 1;
		Error += TextureDDS == Convert ? 0 : 1;

		GLI_ASSERT(!Error);

		return Error;
	}
}//namespace load_file

int main()
{
	int Error = 0;

	Error += load_file::test();
	Error += convert_norm_unsigned_to_float::test();
	Error += convert_norm_signed_to_float::test();
	Error += convert_float_to_norm::test();
	Error += convert_norm_roundtrip::test();
	Error += convert_norm_channel_default::test();
	Error += convert_norm_quantisation_error::test();
	Error += r8unorm::test();
	Error += rg8unorm::test();
	Error += rgb8unorm::test();
	Error += r16unorm::test();
	Error += rg16unorm::test();
	Error += rgb16unorm::test();
	Error += rgb10a2norm::test();
	Error += rgba_dxt1unorm::test();
	Error += rgba_dxt3unorm::test();
	Error += rgba_dxt5unorm::test();
	Error += r_bc4unorm::test();
	Error += rg_bc5unorm::test();

	return Error;
}

