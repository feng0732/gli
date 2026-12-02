/// @file core_convert_block_edge.cpp
/// @brief Edge handling for compressed BC/S3TC block decoding.
///
/// Compressed textures store whole 4x4 blocks even when the image extent is not
/// a multiple of the block extent. These tests verify that:
///  - every valid texel of 1-pixel, odd-sized and multi-level/multi-layer
///    textures is decoded from the correct edge block,
///  - data of neighbouring blocks (and bytes outside the addressed block) can
///    never influence the result,
///  - complete blocks keep their established decoding result,
///  - empty input is handled as an empty conversion result.

#include <gli/gli.hpp>
#include <gli/convert.hpp>
#include <gli/core/bc.hpp>
#include <gli/core/s3tc.hpp>

#include <cstdio>
#include <cstring>
#include <memory>

namespace
{
	typedef gli::detail::dxt1_block dxt1_block;
	typedef gli::detail::dxt3_block dxt3_block;
	typedef gli::detail::dxt5_block dxt5_block;
	typedef gli::detail::bc4_block bc4_block;
	typedef gli::detail::bc5_block bc5_block;
	typedef gli::detail::texel_block4x4 texel_block4x4;

	// Deterministic pseudo-random byte pattern, distinct for every seed.
	void fill_pattern_bytes(void* Data, std::size_t Size, unsigned Seed)
	{
		unsigned char* Bytes = static_cast<unsigned char*>(Data);
		unsigned State = Seed ? Seed : 1u;
		for(std::size_t i = 0; i < Size; ++i)
		{
			State ^= State << 13;
			State ^= State >> 17;
			State ^= State << 5;
			Bytes[i] = static_cast<unsigned char>((State >> 24) ^ static_cast<unsigned>(i * 37u + 11u));
		}
	}

	// Fill a block so that every texel decodes to the block's endpoint-0 colour
	// (and, where applicable, endpoint-0 alpha). The value is derived from the
	// seed so different blocks carry different signatures.
	void fill_dxt1_solid(dxt1_block& Block, unsigned Seed)
	{
		Block.Color0 = static_cast<gli::uint16>(0xE000u ^ ((Seed * 0x0101u) & 0x1FFFu));
		Block.Color1 = 0;
		for(unsigned r = 0; r < 4; ++r)
			Block.Row[r] = 0;
	}

	void fill_dxt3_solid(dxt3_block& Block, unsigned Seed)
	{
		Block.Color0 = static_cast<gli::uint16>(0xE000u ^ ((Seed * 0x0101u) & 0x1FFFu));
		Block.Color1 = 0;
		for(unsigned r = 0; r < 4; ++r)
		{
			Block.Row[r] = 0;
			Block.AlphaRow[r] = 0xFFFFu; // every 4-bit alpha index selects 1.0
		}
	}

	void fill_dxt5_solid(dxt5_block& Block, unsigned Seed)
	{
		Block.Color0 = static_cast<gli::uint16>(0xE000u ^ ((Seed * 0x0101u) & 0x1FFFu));
		Block.Color1 = 0;
		for(unsigned r = 0; r < 4; ++r)
			Block.Row[r] = 0;
		Block.Alpha[0] = 255;
		Block.Alpha[1] = 0;
		for(unsigned i = 0; i < 6; ++i)
			Block.AlphaBitmap[i] = 0; // all 3-bit alpha indices select Alpha[0]
	}

	void fill_bc4_solid(bc4_block& Block, unsigned Seed, bool Signed)
	{
		Block.Red0 = static_cast<gli::uint8>(32u + (Seed * 29u) % 200u);
		Block.Red1 = 0;
		(void)Signed; // the unorm/snorm decoders both use index 0 -> Red0 endpoint
		for(unsigned i = 0; i < 6; ++i)
			Block.Bitmap[i] = 0;
	}

	void fill_bc5_solid(bc5_block& Block, unsigned Seed)
	{
		Block.Red0 = static_cast<gli::uint8>(32u + (Seed * 29u) % 200u);
		Block.Red1 = 0;
		Block.Green0 = static_cast<gli::uint8>(48u + (Seed * 47u) % 190u);
		Block.Green1 = 0;
		for(unsigned i = 0; i < 6; ++i)
		{
			Block.RedBitmap[i] = 0;
			Block.GreenBitmap[i] = 0;
		}
	}

	template <typename T>
	bool equal_components(T const& A, T const& B)
	{
		for(int i = 0; i < T::length(); ++i)
			if(A[i] != B[i])
				return false;
		return true;
	}

	// Traits tying each decodable block format to its block type, decoder and
	// a float destination format that stores decoded values without quantization.
	struct ModeDXT1
	{
		typedef dxt1_block Block;
		typedef glm::f32vec4 DstVec;

		static gli::format source_format() { return gli::FORMAT_RGBA_DXT1_UNORM_BLOCK8; }
		static gli::format destination_format() { return gli::FORMAT_RGBA32_SFLOAT_PACK32; }

		static glm::vec4 decode(Block const& B, int X, int Y)
		{
			return gli::detail::decompress_dxt1(B, gli::extent2d(X, Y));
		}
		static texel_block4x4 decode_block(Block const& B)
		{
			return gli::detail::decompress_dxt1_block(B);
		}
		static DstVec project(glm::vec4 const& V) { return DstVec(V); }
		static void fill_solid(Block& B, unsigned Seed) { fill_dxt1_solid(B, Seed); }
		static void fill_pattern(Block& B, unsigned Seed) { fill_pattern_bytes(&B, sizeof(B), Seed); }
	};

	struct ModeDXT3
	{
		typedef dxt3_block Block;
		typedef glm::f32vec4 DstVec;

		static gli::format source_format() { return gli::FORMAT_RGBA_DXT3_UNORM_BLOCK16; }
		static gli::format destination_format() { return gli::FORMAT_RGBA32_SFLOAT_PACK32; }

		static glm::vec4 decode(Block const& B, int X, int Y)
		{
			return gli::detail::decompress_dxt3(B, gli::extent2d(X, Y));
		}
		static texel_block4x4 decode_block(Block const& B)
		{
			return gli::detail::decompress_dxt3_block(B);
		}
		static DstVec project(glm::vec4 const& V) { return DstVec(V); }
		static void fill_solid(Block& B, unsigned Seed) { fill_dxt3_solid(B, Seed); }
		static void fill_pattern(Block& B, unsigned Seed) { fill_pattern_bytes(&B, sizeof(B), Seed); }
	};

	struct ModeDXT5
	{
		typedef dxt5_block Block;
		typedef glm::f32vec4 DstVec;

		static gli::format source_format() { return gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16; }
		static gli::format destination_format() { return gli::FORMAT_RGBA32_SFLOAT_PACK32; }

		static glm::vec4 decode(Block const& B, int X, int Y)
		{
			return gli::detail::decompress_dxt5(B, gli::extent2d(X, Y));
		}
		static texel_block4x4 decode_block(Block const& B)
		{
			return gli::detail::decompress_dxt5_block(B);
		}
		static DstVec project(glm::vec4 const& V) { return DstVec(V); }
		static void fill_solid(Block& B, unsigned Seed) { fill_dxt5_solid(B, Seed); }
		static void fill_pattern(Block& B, unsigned Seed) { fill_pattern_bytes(&B, sizeof(B), Seed); }
	};

	struct ModeBC4UNORM
	{
		typedef bc4_block Block;
		typedef glm::f32vec1 DstVec;

		static gli::format source_format() { return gli::FORMAT_R_ATI1N_UNORM_BLOCK8; }
		static gli::format destination_format() { return gli::FORMAT_R32_SFLOAT_PACK32; }

		static glm::vec4 decode(Block const& B, int X, int Y)
		{
			return gli::detail::decompress_bc4unorm(B, gli::extent2d(X, Y));
		}
		static texel_block4x4 decode_block(Block const& B)
		{
			return gli::detail::decompress_bc4unorm_block(B);
		}
		static DstVec project(glm::vec4 const& V) { return DstVec(V.x); }
		static void fill_solid(Block& B, unsigned Seed) { fill_bc4_solid(B, Seed, false); }
		static void fill_pattern(Block& B, unsigned Seed) { fill_pattern_bytes(&B, sizeof(B), Seed); }
	};

	struct ModeBC4SNORM
	{
		typedef bc4_block Block;
		typedef glm::f32vec1 DstVec;

		static gli::format source_format() { return gli::FORMAT_R_ATI1N_SNORM_BLOCK8; }
		static gli::format destination_format() { return gli::FORMAT_R32_SFLOAT_PACK32; }

		static glm::vec4 decode(Block const& B, int X, int Y)
		{
			return gli::detail::decompress_bc4snorm(B, gli::extent2d(X, Y));
		}
		static texel_block4x4 decode_block(Block const& B)
		{
			return gli::detail::decompress_bc4snorm_block(B);
		}
		static DstVec project(glm::vec4 const& V) { return DstVec(V.x); }
		static void fill_solid(Block& B, unsigned Seed) { fill_bc4_solid(B, Seed, true); }
		static void fill_pattern(Block& B, unsigned Seed) { fill_pattern_bytes(&B, sizeof(B), Seed); }
	};

	struct ModeBC5UNORM
	{
		typedef bc5_block Block;
		typedef glm::f32vec2 DstVec;

		static gli::format source_format() { return gli::FORMAT_RG_ATI2N_UNORM_BLOCK16; }
		static gli::format destination_format() { return gli::FORMAT_RG32_SFLOAT_PACK32; }

		static glm::vec4 decode(Block const& B, int X, int Y)
		{
			return gli::detail::decompress_bc5unorm(B, gli::extent2d(X, Y));
		}
		static texel_block4x4 decode_block(Block const& B)
		{
			return gli::detail::decompress_bc5unorm_block(B);
		}
		static DstVec project(glm::vec4 const& V) { return DstVec(V.x, V.y); }
		static void fill_solid(Block& B, unsigned Seed) { fill_bc5_solid(B, Seed); }
		static void fill_pattern(Block& B, unsigned Seed) { fill_pattern_bytes(&B, sizeof(B), Seed); }
	};

	struct ModeBC5SNORM
	{
		typedef bc5_block Block;
		typedef glm::f32vec2 DstVec;

		static gli::format source_format() { return gli::FORMAT_RG_ATI2N_SNORM_BLOCK16; }
		static gli::format destination_format() { return gli::FORMAT_RG32_SFLOAT_PACK32; }

		static glm::vec4 decode(Block const& B, int X, int Y)
		{
			return gli::detail::decompress_bc5snorm(B, gli::extent2d(X, Y));
		}
		static texel_block4x4 decode_block(Block const& B)
		{
			return gli::detail::decompress_bc5snorm_block(B);
		}
		static DstVec project(glm::vec4 const& V) { return DstVec(V.x, V.y); }
		static void fill_solid(Block& B, unsigned Seed) { fill_bc5_solid(B, Seed); }
		static void fill_pattern(Block& B, unsigned Seed) { fill_pattern_bytes(&B, sizeof(B), Seed); }
	};

	int block_counts(int Extent, int BlockExtent, int& Blocks)
	{
		Blocks = (Extent + BlockExtent - 1) / BlockExtent;
		return Blocks;
	}

	// Validate every valid texel of a 2D texture against a reference that
	// selects blocks with the correct ceiling-rounded grid.
	template <typename Mode>
	int check_2d(int Width, int Height, int Levels, bool UsePattern)
	{
		typedef typename Mode::Block Block;
		typedef typename Mode::DstVec DstVec;

		int Error = 0;
		gli::texture2d Texture(Mode::source_format(), gli::extent2d(Width, Height), static_cast<gli::texture2d::size_type>(Levels));

		GLI_ASSERT(!Texture.empty());
		GLI_ASSERT(sizeof(Block) == gli::block_size(Mode::source_format()));

		for(int Level = 0; Level < static_cast<int>(Texture.levels()); ++Level)
		{
			gli::extent2d const LevelExtent = Texture.extent(static_cast<gli::texture2d::size_type>(Level));
			int BlocksX = 0, BlocksY = 0;
			block_counts(LevelExtent.x, 4, BlocksX);
			block_counts(LevelExtent.y, 4, BlocksY);

			Block* Base = Texture.data<Block>(0, 0, static_cast<gli::texture2d::size_type>(Level));
			for(int By = 0; By < BlocksY; ++By)
			for(int Bx = 0; Bx < BlocksX; ++Bx)
			{
				unsigned const Seed = static_cast<unsigned>((Level + 1) * 100000 + By * BlocksX + Bx + 1);
				Block& B = Base[By * BlocksX + Bx];
				if(UsePattern)
					Mode::fill_pattern(B, Seed);
				else
					Mode::fill_solid(B, Seed);
			}
		}

		gli::texture2d Converted = gli::convert(Texture, Mode::destination_format());

		for(int Level = 0; Level < static_cast<int>(Texture.levels()); ++Level)
		{
			gli::extent2d const LevelExtent = Texture.extent(static_cast<gli::texture2d::size_type>(Level));
			int BlocksX = 0, BlocksY = 0;
			block_counts(LevelExtent.x, 4, BlocksX);
			block_counts(LevelExtent.y, 4, BlocksY);

			Block const* Base = Texture.data<Block>(0, 0, static_cast<gli::texture2d::size_type>(Level));

			for(int Y = 0; Y < LevelExtent.y; ++Y)
			for(int X = 0; X < LevelExtent.x; ++X)
			{
				int const Bx = X / 4;
				int const By = Y / 4;
				Block const& B = Base[By * BlocksX + Bx];

				DstVec const Expected = Mode::project(Mode::decode(B, X % 4, Y % 4));
				DstVec const Actual = Converted.load<DstVec>(
					gli::extent2d(X, Y), static_cast<gli::texture2d::size_type>(Level));

				if(!equal_components(Actual, Expected))
				{
					if(Error < 8)
						std::printf("  [%s] 2d %dx%d L%d pixel (%d,%d) block(%d,%d): mismatch\n",
							Mode::source_format() == gli::FORMAT_RGBA_DXT1_UNORM_BLOCK8 ? "DXT1" :
							Mode::source_format() == gli::FORMAT_RGBA_DXT3_UNORM_BLOCK16 ? "DXT3" :
							Mode::source_format() == gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16 ? "DXT5" :
							Mode::source_format() == gli::FORMAT_R_ATI1N_UNORM_BLOCK8 ? "BC4U" :
							Mode::source_format() == gli::FORMAT_R_ATI1N_SNORM_BLOCK8 ? "BC4S" :
							Mode::source_format() == gli::FORMAT_RG_ATI2N_UNORM_BLOCK16 ? "BC5U" : "BC5S",
							Width, Height, Level, X, Y, Bx, By);
					++Error;
				}
			}
		}

		return Error;
	}

	// Same validation for a 2D texture array: every layer has its own block
	// array and the layer offset must not mix layers.
	template <typename Mode>
	int check_2d_array(int Width, int Height, int Layers)
	{
		typedef typename Mode::Block Block;
		typedef typename Mode::DstVec DstVec;

		int Error = 0;
		gli::texture2d_array Texture(
			Mode::source_format(), gli::extent2d(Width, Height),
			static_cast<gli::texture2d_array::size_type>(Layers), 1);

		GLI_ASSERT(!Texture.empty());

		int BlocksX = 0, BlocksY = 0;
		block_counts(Width, 4, BlocksX);
		block_counts(Height, 4, BlocksY);

		for(int Layer = 0; Layer < Layers; ++Layer)
		{
			Block* Base = Texture.data<Block>(
				static_cast<gli::texture2d_array::size_type>(Layer), 0, 0);
			for(int By = 0; By < BlocksY; ++By)
			for(int Bx = 0; Bx < BlocksX; ++Bx)
			{
				unsigned const Seed = static_cast<unsigned>((Layer + 1) * 1000 + By * BlocksX + Bx + 1);
				Mode::fill_pattern(Base[By * BlocksX + Bx], Seed);
			}
		}

		gli::texture2d_array Converted = gli::convert(Texture, Mode::destination_format());

		for(int Layer = 0; Layer < Layers; ++Layer)
		for(int Y = 0; Y < Height; ++Y)
		for(int X = 0; X < Width; ++X)
		{
			int const Bx = X / 4;
			int const By = Y / 4;
			Block const& B = Texture.data<Block>(
				static_cast<gli::texture2d_array::size_type>(Layer), 0, 0)[By * BlocksX + Bx];

			DstVec const Expected = Mode::project(Mode::decode(B, X % 4, Y % 4));
			DstVec const Actual = Converted.load<DstVec>(
				gli::extent2d(X, Y),
				static_cast<gli::texture2d_array::size_type>(Layer), 0);

			if(!equal_components(Actual, Expected))
			{
				if(Error < 8)
					std::printf("  [%s] array %dx%d layers=%d L%d pixel (%d,%d): mismatch\n",
						"bc", Width, Height, Layers, Layer, X, Y);
				++Error;
			}
		}

		return Error;
	}

	// Same validation for a cube texture: each of the six faces has its own
	// block array and the face offset must not mix faces.
	template <typename Mode>
	int check_cube(int Width, int Height)
	{
		typedef typename Mode::Block Block;
		typedef typename Mode::DstVec DstVec;

		int Error = 0;
		gli::texture_cube Texture(
			Mode::source_format(), gli::extent2d(Width, Height), 1);

		GLI_ASSERT(!Texture.empty());

		int BlocksX = 0, BlocksY = 0;
		block_counts(Width, 4, BlocksX);
		block_counts(Height, 4, BlocksY);

		for(int Face = 0; Face < 6; ++Face)
		{
			Block* Base = Texture.data<Block>(
				0, static_cast<gli::texture_cube::size_type>(Face), 0);
			for(int By = 0; By < BlocksY; ++By)
			for(int Bx = 0; Bx < BlocksX; ++Bx)
			{
				unsigned const Seed = static_cast<unsigned>((Face + 1) * 1000 + By * BlocksX + Bx + 1);
				Mode::fill_pattern(Base[By * BlocksX + Bx], Seed);
			}
		}

		gli::texture_cube Converted = gli::convert(Texture, Mode::destination_format());

		for(int Face = 0; Face < 6; ++Face)
		for(int Y = 0; Y < Height; ++Y)
		for(int X = 0; X < Width; ++X)
		{
			int const Bx = X / 4;
			int const By = Y / 4;
			Block const& B = Texture.data<Block>(
				0, static_cast<gli::texture_cube::size_type>(Face), 0)[By * BlocksX + Bx];

			DstVec const Expected = Mode::project(Mode::decode(B, X % 4, Y % 4));
			DstVec const Actual = Converted.load<DstVec>(
				gli::extent2d(X, Y),
				static_cast<gli::texture_cube::size_type>(Face), 0);

			if(!equal_components(Actual, Expected))
			{
				if(Error < 8)
					std::printf("  [%s] cube %dx%d face=%d pixel (%d,%d): mismatch\n",
						"bc", Width, Height, Face, X, Y);
				++Error;
			}
		}

		return Error;
	}

	// The single-texel decoder must agree with the full-block decoder for all
	// 16 coordinates when the block lives in a exactly-sized allocation (ASan
	// verifies no access outside the block).
	template <typename Mode>
	int check_tight_block()
	{
		typedef typename Mode::Block Block;

		int Error = 0;
		std::unique_ptr<unsigned char[]> Storage(new unsigned char[sizeof(Block)]);
		Block* B = reinterpret_cast<Block*>(Storage.get());
		Mode::fill_pattern(*B, 0x9E3779B9u);

		texel_block4x4 const Full = Mode::decode_block(*B);
		for(int Y = 0; Y < 4; ++Y)
		for(int X = 0; X < 4; ++X)
		{
			glm::vec4 const One = Mode::decode(*B, X, Y);
			glm::vec4 const Whole = Full.Texel[Y][X];
			for(int C = 0; C < 4; ++C)
			{
				if(One[C] != Whole[C])
				{
					++Error;
					if(Error < 8)
						std::printf("  block decoder disagreement at (%d,%d) component %d\n", X, Y, C);
				}
			}
		}
		return Error;
	}

	// Validation for a 3D compressed texture: blocks are stacked along z with
	// block extent z == 1, so the z stride is the x*y block slice count.
	template <typename Mode>
	int check_3d(int Width, int Height, int Depth)
	{
		typedef typename Mode::Block Block;
		typedef typename Mode::DstVec DstVec;

		int Error = 0;
		gli::texture3d Texture(
			Mode::source_format(), gli::extent3d(Width, Height, Depth), 1);

		GLI_ASSERT(!Texture.empty());

		int BlocksX = 0, BlocksY = 0, BlocksZ = 0;
		block_counts(Width, 4, BlocksX);
		block_counts(Height, 4, BlocksY);
		block_counts(Depth, 1, BlocksZ);
		int const BlocksInSlice = BlocksX * BlocksY;

		Block* Base = Texture.data<Block>(0, 0, 0);
		for(int Bz = 0; Bz < BlocksZ; ++Bz)
		for(int By = 0; By < BlocksY; ++By)
		for(int Bx = 0; Bx < BlocksX; ++Bx)
		{
			unsigned const Seed = static_cast<unsigned>((Bz + 1) * 10000 + By * BlocksX + Bx + 1);
			Mode::fill_pattern(Base[Bz * BlocksInSlice + By * BlocksX + Bx], Seed);
		}

		gli::texture3d Converted = gli::convert(Texture, Mode::destination_format());

		for(int Z = 0; Z < Depth; ++Z)
		for(int Y = 0; Y < Height; ++Y)
		for(int X = 0; X < Width; ++X)
		{
			int const Bx = X / 4;
			int const By = Y / 4;
			int const Bz = Z / 1;
			Block const& B = Base[Bz * BlocksInSlice + By * BlocksX + Bx];

			DstVec const Expected = Mode::project(Mode::decode(B, X % 4, Y % 4));
			DstVec const Actual = Converted.load<DstVec>(gli::extent3d(X, Y, Z), 0);

			if(!equal_components(Actual, Expected))
			{
				if(Error < 8)
					std::printf("  [%s] 3d %dx%dx%d pixel (%d,%d,%d): mismatch\n",
						"bc", Width, Height, Depth, X, Y, Z);
				++Error;
			}
		}

		return Error;
	}

	// Empty input must convert to an empty texture instead of asserting,
	// hanging or reading invalid extents.
	int check_empty_input()
	{
		int Error = 0;

		{
			gli::texture2d Source;
			gli::texture2d Result = gli::convert(Source, gli::FORMAT_RGBA32_SFLOAT_PACK32);
			if(!Source.empty() || !Result.empty())
			{
				std::printf("  empty texture2d convert did not return an empty texture\n");
				++Error;
			}
		}
		{
			gli::texture2d_array Source;
			gli::texture2d_array Result = gli::convert(Source, gli::FORMAT_RGBA8_UNORM_PACK8);
			if(!Source.empty() || !Result.empty())
			{
				std::printf("  empty texture2d_array convert did not return an empty texture\n");
				++Error;
			}
		}
		{
			gli::texture3d Source;
			gli::texture3d Result = gli::convert(Source, gli::FORMAT_RGBA8_UNORM_PACK8);
			if(!Source.empty() || !Result.empty())
			{
				std::printf("  empty texture3d convert did not return an empty texture\n");
				++Error;
			}
		}
		{
			// A default-constructed texture has FORMAT_UNDEFINED; the early
			// empty return must not touch format tables.
			gli::texture2d Source;
			gli::texture2d Result = gli::convert(Source, gli::FORMAT_R8_UNORM_PACK8);
			if(Result.empty())
				return Error;
			std::printf("  empty texture2d -> R8 convert returned non-empty\n");
			++Error;
		}

		return Error;
	}

	// Explicit readable checks for the headline edge sizes on DXT1: a 1x1
	// texture and a 5x5 texture whose four edge blocks carry known solids.
	int check_dxt1_known_values()
	{
		int Error = 0;

		{
			gli::texture2d Texture(gli::FORMAT_RGBA_DXT1_UNORM_BLOCK8, gli::extent2d(1, 1), 1);
			dxt1_block& Block = Texture.data<dxt1_block>(0, 0, 0)[0];
			fill_dxt1_solid(Block, 7);

			gli::texture2d Converted = gli::convert(Texture, gli::FORMAT_RGBA32_SFLOAT_PACK32);
			glm::f32vec4 const Actual = Converted.load<glm::f32vec4>(gli::extent2d(0, 0), 0);
			glm::vec4 const Expected = gli::detail::decompress_dxt1(Block, gli::extent2d(0, 0));
			if(!equal_components(Actual, glm::f32vec4(Expected)))
			{
				std::printf("  DXT1 1x1 value mismatch\n");
				++Error;
			}
		}

		{
			gli::texture2d Texture(gli::FORMAT_RGBA_DXT1_UNORM_BLOCK8, gli::extent2d(5, 5), 1);
			int const BlocksX = 2, BlocksY = 2;
			for(int By = 0; By < BlocksY; ++By)
			for(int Bx = 0; Bx < BlocksX; ++Bx)
				fill_dxt1_solid(Texture.data<dxt1_block>(0, 0, 0)[By * BlocksX + Bx],
					static_cast<unsigned>(By * BlocksX + Bx + 1));

			gli::texture2d Converted = gli::convert(Texture, gli::FORMAT_RGBA32_SFLOAT_PACK32);

			// The four corners of the 5x5 image live in four different blocks.
			struct Corner { int X, Y, BlockIndex; };
			Corner Corners[] = {
				{ 0, 0, 0 }, // block (0,0)
				{ 4, 0, 1 }, // block (1,0) - edge column
				{ 0, 4, 2 }, // block (0,1) - edge row
				{ 4, 4, 3 }  // block (1,1) - corner edge block
			};
			for(std::size_t C = 0; C < sizeof(Corners) / sizeof(Corners[0]); ++C)
			{
				Corner const& Corner = Corners[C];
				dxt1_block const& Block = Texture.data<dxt1_block>(0, 0, 0)[Corner.BlockIndex];
				glm::f32vec4 const Expected(gli::detail::decompress_dxt1(Block,
					gli::extent2d(Corner.X % 4, Corner.Y % 4)));
				glm::f32vec4 const Actual = Converted.load<glm::f32vec4>(
					gli::extent2d(Corner.X, Corner.Y), 0);
				if(!equal_components(Actual, Expected))
				{
					std::printf("  DXT1 5x5 corner (%d,%d) selected wrong block\n", Corner.X, Corner.Y);
					++Error;
				}
			}
		}

		return Error;
	}

	// Sizes covering 1 pixel, both axes shorter/longer than a block, odd and
	// non-multiple dimensions, and multi-block edge grids.
	template <typename Mode>
	int check_size_matrix()
	{
		int Error = 0;
		int const Sizes[][2] = {
			{ 1, 1 },   // single pixel
			{ 1, 2 }, { 2, 1 },
			{ 2, 3 }, { 3, 2 },
			{ 3, 5 }, { 5, 3 },
			{ 4, 4 },  // exactly one complete block
			{ 5, 5 },  // odd, 2x2 edge blocks
			{ 7, 3 }, { 3, 7 },
			{ 8, 4 }, { 4, 8 }, // complete block grids
			{ 9, 1 }, { 1, 9 },
			{ 13, 9 }, // 4x3 block grid with both edges partial
			{ 17, 15 } // larger odd edge
		};
		for(std::size_t S = 0; S < sizeof(Sizes) / sizeof(Sizes[0]); ++S)
		{
			Error += check_2d<Mode>(Sizes[S][0], Sizes[S][1], 1, true);
			Error += check_2d<Mode>(Sizes[S][0], Sizes[S][1], 1, false);
		}
		// Multi-level mip chain with shrinking edge extents.
		Error += check_2d<Mode>(13, 9, 4, true);
		// Multiple array layers.
		Error += check_2d_array<Mode>(5, 5, 3);
		// Six cube faces with an odd edge size.
		Error += check_cube<Mode>(5, 5);
		// Tight single-block decode / no out-of-block access.
		Error += check_tight_block<Mode>();
		return Error;
	}
}//namespace

int main()
{
	int Error = 0;

	Error += check_dxt1_known_values();
	Error += check_empty_input();

	Error += check_size_matrix<ModeDXT1>();
	Error += check_size_matrix<ModeDXT3>();
	Error += check_size_matrix<ModeDXT5>();
	Error += check_size_matrix<ModeBC4UNORM>();
	Error += check_size_matrix<ModeBC4SNORM>();
	Error += check_size_matrix<ModeBC5UNORM>();
	Error += check_size_matrix<ModeBC5SNORM>();

	// A couple of extra multi-layer checks on other targets.
	Error += check_2d_array<ModeDXT5>(7, 7, 4);
	Error += check_2d_array<ModeBC5UNORM>(3, 11, 2);

	// 3D block stacking with an odd depth.
	Error += check_3d<ModeDXT1>(5, 5, 3);
	Error += check_3d<ModeDXT5>(7, 3, 2);
	Error += check_3d<ModeBC4UNORM>(3, 7, 4);

	if(Error == 0)
		std::printf("core_convert_block_edge: all checks passed\n");
	else
		std::printf("core_convert_block_edge: %d error(s)\n", Error);

	return Error;
}
