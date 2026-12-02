/// @brief Overflow-safe derivation of texture layout sizes.
/// @file gli/core/size_check.hpp
///
/// The texture dimension type (@c gli::extent3d) is a signed 32-bit vector
/// while every byte count is expressed in @c std::size_t. The layout size is
/// the product of several quantities: rounded-up block counts per dimension,
/// the block size, the number of mip levels, faces and array layers. Each of
/// those intermediate products and every block round-up is computed here with
/// explicit bounds checks so that an unrepresentable total is reported as a
/// failure instead of wrapping into a small buffer size.

#pragma once

// STD
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>

#include "../type.hpp"
#include "../format.hpp"

namespace gli
{
	/// Exception raised when a texture layout cannot be validated or its total
	/// byte size cannot be represented by @c std::size_t.
	///
	/// Constructors of @c storage_linear and @c texture throw this exception
	/// before allocating any storage. The @c detail layout predicates below
	/// provide the non-throwing form of the same calculations.
	class size_error : public std::length_error
	{
	public:
		explicit size_error(std::string const& Message)
			: std::length_error(Message)
		{}

		explicit size_error(char const* Message)
			: std::length_error(Message)
		{}
	};

	namespace detail
	{
		typedef std::size_t size_type;

		/// Checked unsigned multiplication. Returns false when @c A * B is not
		/// representable in @c size_type.
		inline bool checked_mul(size_type A, size_type B, size_type& Result)
		{
			if(A != 0 && B > std::numeric_limits<size_type>::max() / A)
				return false;

			Result = A * B;
			return true;
		}

		/// Checked unsigned addition. Returns false when @c A + B is not
		/// representable in @c size_type.
		inline bool checked_add(size_type A, size_type B, size_type& Result)
		{
			if(B > std::numeric_limits<size_type>::max() - A)
				return false;

			Result = A + B;
			return true;
		}

		/// Checked inclusive range count @c Max - Base + 1 for unsigned indices.
		inline bool range_count(size_type Base, size_type Max, size_type& Count)
		{
			if(Base > Max)
				return false;

			return checked_add(Max - Base, 1, Count);
		}

		/// Convert a signed texture dimension component to an unsigned size.
		///
		/// Texture dimensions are strictly positive. Zero and negative values
		/// are illegal inputs: converting a negative @c int directly to
		/// @c size_t would reinterpret it as a huge unsigned dimension and
		/// produce either an overflow or a misleadingly clamped layout.
		inline bool dimension_to_size(int Value, size_type& Out)
		{
			if(Value <= 0)
				return false;

			Out = static_cast<size_type>(Value);
			return true;
		}

		/// Validate a format and return its block size as an unsigned count.
		/// Throws @c size_error for an out-of-range format or a zero block size.
		inline size_type checked_block_size(format Format)
		{
			if(!is_valid(Format))
				throw size_error("gli: invalid texture format");

			size_type const BlockSize = static_cast<size_type>(gli::block_size(Format));
			if(BlockSize == 0)
				throw size_error("gli: texture format has a zero block size");

			return BlockSize;
		}

		/// Validate a format and return its block extent with positive components.
		inline ivec3 checked_block_extent(format Format)
		{
			if(!is_valid(Format))
				throw size_error("gli: invalid texture format");

			ivec3 const BlockExtent = gli::block_extent(Format);
			if(BlockExtent.x <= 0 || BlockExtent.y <= 0 || BlockExtent.z <= 0)
				throw size_error("gli: texture format has an invalid block extent");

			return BlockExtent;
		}

		/// Safely derive one mipmap level extent component from the base extent.
		///
		/// GLI halves the base dimension for every mip level and never goes
		/// below one texel. The shift is performed on an unsigned value with a
		/// saturated shift count, so a level index larger than the value width
		/// cannot invoke undefined behavior; every level at or beyond the value
		/// width collapses to the one-texel mip tail.
		inline size_type mip_level_extent(size_type BaseExtent, size_type Level)
		{
			size_type Shifted;

			if(Level >= static_cast<size_type>(std::numeric_limits<int>::digits))
				Shifted = 0;
			else
				Shifted = BaseExtent >> Level;

			return Shifted >= 1 ? Shifted : 1;
		}

		/// Round an extent component up to a multiple of a block extent
		/// component and return the resulting block count.
		///
		/// The round-up expression @c Extent + BlockExtent - 1 is evaluated with
		/// a checked addition so it cannot wrap.
		inline bool block_count_component(size_type Extent, size_type BlockExtent, size_type& Count)
		{
			if(BlockExtent == 0 || Extent == 0)
				return false;

			size_type RoundedUp;
			if(!checked_add(Extent, BlockExtent - 1, RoundedUp))
				return false;

			Count = RoundedUp / BlockExtent;
			return true;
		}

		/// Layout description of a single mipmap level.
		struct level_layout
		{
			size_type BlockCountX;
			size_type BlockCountY;
			size_type BlockCountZ;
			size_type BlockCount;	///< BlockCountX * BlockCountY * BlockCountZ
			size_type Bytes;		///< BlockCount * BlockSize
		};

		/// Derive the block grid and byte size of one mipmap level from the
		/// format block parameters. Every product is checked.
		inline bool compute_level_layout(
			size_type BlockSize,
			ivec3 const& BlockExtent,
			extent3d const& BaseExtent,
			size_type Level,
			level_layout& Layout)
		{
			if(BlockSize == 0
				|| BlockExtent.x <= 0 || BlockExtent.y <= 0 || BlockExtent.z <= 0)
			{
				return false;
			}

			size_type Base[3];
			if(!dimension_to_size(BaseExtent.x, Base[0])
				|| !dimension_to_size(BaseExtent.y, Base[1])
				|| !dimension_to_size(BaseExtent.z, Base[2]))
			{
				return false;
			}

			size_type LevelExtent[3];
			LevelExtent[0] = mip_level_extent(Base[0], Level);
			LevelExtent[1] = mip_level_extent(Base[1], Level);
			LevelExtent[2] = mip_level_extent(Base[2], Level);

			size_type Count[3];
			if(!block_count_component(LevelExtent[0], static_cast<size_type>(BlockExtent.x), Count[0])
				|| !block_count_component(LevelExtent[1], static_cast<size_type>(BlockExtent.y), Count[1])
				|| !block_count_component(LevelExtent[2], static_cast<size_type>(BlockExtent.z), Count[2]))
			{
				return false;
			}

			Layout.BlockCountX = Count[0];
			Layout.BlockCountY = Count[1];
			Layout.BlockCountZ = Count[2];

			size_type Blocks;
			if(!checked_mul(Count[0], Count[1], Blocks))
				return false;
			if(!checked_mul(Blocks, Count[2], Blocks))
				return false;
			Layout.BlockCount = Blocks;

			if(!checked_mul(Blocks, BlockSize, Layout.Bytes))
				return false;

			return true;
		}

		/// Format-forwarding wrapper around @c compute_level_layout.
		inline bool compute_level_layout(
			format Format,
			extent3d const& BaseExtent,
			size_type Level,
			level_layout& Layout)
		{
			if(!is_valid(Format))
				return false;

			return compute_level_layout(
				static_cast<size_type>(gli::block_size(Format)),
				gli::block_extent(Format),
				BaseExtent, Level, Layout);
		}

		/// Compute the base-level (level 0) block grid as a signed extent
		/// vector. For valid positive signed extents the block counts always
		/// fit in @c int.
		inline bool compute_base_block_count(
			format Format,
			extent3d const& Extent,
			extent3d& BlockCount)
		{
			level_layout Layout;
			if(!compute_level_layout(Format, Extent, 0, Layout))
				return false;

			BlockCount = extent3d(
				static_cast<int>(Layout.BlockCountX),
				static_cast<int>(Layout.BlockCountY),
				static_cast<int>(Layout.BlockCountZ));

			return true;
		}

		/// Throwing form of @c compute_base_block_count for constructor use.
		inline extent3d base_block_count_or_throw(format Format, extent3d const& Extent)
		{
			extent3d BlockCount;
			if(!compute_base_block_count(Format, Extent, BlockCount))
				throw size_error("gli::storage_linear: invalid format, non-positive dimension or block count overflow");

			return BlockCount;
		}

		/// Sum the byte sizes of the mipmap levels in the inclusive range
		/// [BaseLevel, MaxLevel].
		///
		/// Level extents stop shrinking after @c numeric_limits<int>::digits
		/// shifts and the per-level size is then the constant one-block tail.
		/// The shrinking prefix is evaluated level by level (at most 31
		/// iterations for the signed 32-bit extent type) and the constant tail
		/// is multiplied once, so arbitrarily large level counts stay bounded
		/// and every accumulation is checked.
		inline bool sum_level_bytes(
			size_type BlockSize,
			ivec3 const& BlockExtent,
			extent3d const& BaseExtent,
			size_type BaseLevel,
			size_type MaxLevel,
			size_type& TotalBytes)
		{
			if(BaseLevel > MaxLevel)
				return false;

			TotalBytes = 0;

			size_type const TailLevel = static_cast<size_type>(std::numeric_limits<int>::digits);

			// Exact sizes for the shrinking prefix of the chain.
			size_type PrefixMax = MaxLevel;
			if(PrefixMax >= TailLevel)
				PrefixMax = TailLevel - 1;

			for(size_type Level = BaseLevel; Level <= PrefixMax; ++Level)
			{
				level_layout Layout;
				if(!compute_level_layout(BlockSize, BlockExtent, BaseExtent, Level, Layout))
					return false;

				if(!checked_add(TotalBytes, Layout.Bytes, TotalBytes))
					return false;

				if(Level == std::numeric_limits<size_type>::max())
					break;
			}

			// Constant one-block mip tail for every level at/after TailLevel.
			if(MaxLevel >= TailLevel)
			{
				size_type TailFirst = BaseLevel;
				if(TailFirst < TailLevel)
					TailFirst = TailLevel;

				if(TailFirst <= MaxLevel)
				{
					size_type TailCount;
					if(!range_count(TailFirst, MaxLevel, TailCount))
						return false;

					level_layout TailLayout;
					if(!compute_level_layout(BlockSize, BlockExtent, BaseExtent, TailLevel, TailLayout))
						return false;

					size_type TailBytes;
					if(!checked_mul(TailLayout.Bytes, TailCount, TailBytes))
						return false;

					if(!checked_add(TotalBytes, TailBytes, TotalBytes))
						return false;
				}
			}

			return true;
		}

		/// Derive the complete storage byte size from the stored block
		/// parameters: sum of mip levels per face * faces per layer * layers.
		/// Every factor and accumulation is checked.
		inline bool compute_storage_total(
			size_type BlockSize,
			ivec3 const& BlockExtent,
			extent3d const& Extent,
			size_type Layers,
			size_type Faces,
			size_type Levels,
			size_type& TotalBytes)
		{
			if(Layers == 0 || Faces == 0 || Levels == 0)
				return false;

			size_type FaceBytes;
			if(!sum_level_bytes(BlockSize, BlockExtent, Extent, 0, Levels - 1, FaceBytes))
				return false;

			size_type LayerBytes;
			if(!checked_mul(FaceBytes, Faces, LayerBytes))
				return false;

			if(!checked_mul(LayerBytes, Layers, TotalBytes))
				return false;

			return true;
		}

		/// Throwing form of @c compute_storage_total for constructor use.
		inline size_type storage_total_or_throw(
			size_type BlockSize,
			ivec3 const& BlockExtent,
			extent3d const& Extent,
			size_type Layers,
			size_type Faces,
			size_type Levels)
		{
			size_type TotalBytes = 0;
			if(!compute_storage_total(BlockSize, BlockExtent, Extent, Layers, Faces, Levels, TotalBytes))
			{
				throw size_error(
					"gli::storage_linear: texture size is invalid or exceeds the representable "
					"address range (overflow in dimension rounding, level sum, face or layer count)");
			}

			return TotalBytes;
		}
	}//namespace detail
}//namespace gli
