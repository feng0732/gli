#pragma once

#include "filter_compute.hpp"
#include <limits>
#include <type_traits>

namespace gli{
namespace detail
{
	/// Compute the inclusive source range [Begin, End) contributing to destination texel Dst
	/// along one axis. The ranges partition [0, SrcCount) without gaps or overlaps, so every
	/// source texel is used exactly once. When the source count is odd, the first and last
	/// ranges collapse onto the edge texels (edge replication through clamping), while all
	/// interior ranges stay paired, keeping the filtering footprint symmetric.
	inline void mipmap_source_range(
		int Dst, int DstCount, int SrcCount,
		int & Begin, int & End)
	{
		int const BeginRaw = (2 * Dst * SrcCount) / (2 * DstCount);
		int const EndRaw = (2 * (Dst + 1) * SrcCount) / (2 * DstCount);

		Begin = BeginRaw < SrcCount ? BeginRaw : SrcCount - 1;
		End = EndRaw <= SrcCount ? EndRaw : SrcCount;
		if(End <= Begin)
			End = Begin + 1;
	}

	/// Accumulator type used while gathering the source texels of a destination texel.
	/// Floating point samplers accumulate in a wider floating point type so that the result
	/// is independent of the order in which the source texels are summed. This keeps every
	/// filtering footprint reproducible across the sampler and wrapper code paths and across
	/// compilers, even when a normalized value lands on a quantization boundary.
	template <typename sampler_value_type, typename texel_type>
	struct mipmap_accumulator
	{
		typedef texel_type type;
	};

	template <typename texel_type>
	struct mipmap_accumulator<float, texel_type>
	{
		typedef vec<4, double> type;
	};

	template <typename texel_type>
	struct mipmap_accumulator<double, texel_type>
	{
		typedef vec<4, long double> type;
	};

	/// Reduce a floating point accumulator back to the sampler texel type. The divisor is the
	/// exact number of contributing source texels, guaranteeing normalized weights that sum
	/// to one even on odd dimensions and degenerate single row/column cases.
	template <typename texel_type, typename accum_type>
	inline texel_type mipmap_average(accum_type const & Accum, int Count, std::true_type)
	{
		return texel_type(Accum / static_cast<typename accum_type::value_type>(Count));
	}

	/// Reduce an integer accumulator with integer arithmetic so that averaged results stay
	/// exact and reproducible. Rounding is half away from zero.
	template <typename texel_type, typename accum_type>
	inline texel_type mipmap_average(accum_type const & Accum, int Count, std::false_type)
	{
		typedef typename texel_type::value_type value_type;

		texel_type Result;
		for(length_t Component = 0; Component < texel_type::length(); ++Component)
		{
			value_type const Value = static_cast<value_type>(Accum[Component]);
			Result[Component] = static_cast<value_type>(Value >= 0
				? (Value + static_cast<value_type>(Count) / value_type(2)) / static_cast<value_type>(Count)
				: -((-Value + static_cast<value_type>(Count) / value_type(2)) / static_cast<value_type>(Count)));
		}
		return Result;
	}

	/// Reduce the accumulated source texels of one destination texel.
	template <typename sampler_value_type, typename texel_type, typename accum_type>
	inline texel_type mipmap_reduce(accum_type const & Accum, int Count)
	{
		return mipmap_average<texel_type, accum_type>(Accum, Count,
			std::integral_constant<bool, std::numeric_limits<sampler_value_type>::is_iec559>());
	}

	template <typename texture_type, typename sampler_value_type, typename fetch_func, typename write_func, typename normalized_type, typename texel_type>
	inline void generate_mipmaps_1d
	(
		texture_type & Texture, fetch_func Fetch, write_func Write,
		typename texture_type::size_type BaseLayer, typename texture_type::size_type MaxLayer,
		typename texture_type::size_type BaseFace, typename texture_type::size_type MaxFace,
		typename texture_type::size_type BaseLevel, typename texture_type::size_type MaxLevel,
		filter Min
	)
	{
		typedef typename texture_type::extent_type extent_type;
		typedef typename texture_type::size_type size_type;
		typedef typename extent_type::value_type component_type;
		typedef typename mipmap_accumulator<sampler_value_type, texel_type>::type accum_type;

		for(size_type Layer = BaseLayer; Layer <= MaxLayer; ++Layer)
		for(size_type Face = BaseFace; Face <= MaxFace; ++Face)
		for(size_type Level = BaseLevel; Level < MaxLevel; ++Level)
		{
			extent_type const ExtentSrc = Texture.extent(Level);
			extent_type const ExtentDst = Texture.extent(Level + 1);

			for(component_type i = 0; i < ExtentDst.x; ++i)
			{
				int BeginX = 0, EndX = 0;
				mipmap_source_range(i, ExtentDst.x, ExtentSrc.x, BeginX, EndX);

				if(Min == FILTER_NEAREST)
				{
					int const Middle = (BeginX + EndX - 1) / 2;
					texel_type const Texel = Fetch(Texture, extent_type(Middle), Layer, Face, Level);
					Write(Texture, extent_type(i), Layer, Face, Level + 1, Texel);
				}
				else
				{
					accum_type Accum(0);
					for(int x = BeginX; x < EndX; ++x)
						Accum += accum_type(Fetch(Texture, extent_type(x), Layer, Face, Level));

					Write(Texture, extent_type(i), Layer, Face, Level + 1,
						mipmap_reduce<sampler_value_type, texel_type>(Accum, EndX - BeginX));
				}
			}
		}
	}

	template <typename texture_type, typename sampler_value_type, typename fetch_func, typename write_func, typename normalized_type, typename texel_type>
	inline void generate_mipmaps_2d
	(
		texture_type & Texture, fetch_func Fetch, write_func Write,
		typename texture_type::size_type BaseLayer, typename texture_type::size_type MaxLayer,
		typename texture_type::size_type BaseFace, typename texture_type::size_type MaxFace,
		typename texture_type::size_type BaseLevel, typename texture_type::size_type MaxLevel,
		filter Min
	)
	{
		typedef typename texture_type::extent_type extent_type;
		typedef typename texture_type::size_type size_type;
		typedef typename extent_type::value_type component_type;
		typedef typename mipmap_accumulator<sampler_value_type, texel_type>::type accum_type;

		for(size_type Layer = BaseLayer; Layer <= MaxLayer; ++Layer)
		for(size_type Face = BaseFace; Face <= MaxFace; ++Face)
		for(size_type Level = BaseLevel; Level < MaxLevel; ++Level)
		{
			extent_type const ExtentSrc = Texture.extent(Level);
			extent_type const ExtentDst = Texture.extent(Level + 1);

			for(component_type j = 0; j < ExtentDst.y; ++j)
			for(component_type i = 0; i < ExtentDst.x; ++i)
			{
				int BeginX = 0, EndX = 0;
				int BeginY = 0, EndY = 0;
				mipmap_source_range(i, ExtentDst.x, ExtentSrc.x, BeginX, EndX);
				mipmap_source_range(j, ExtentDst.y, ExtentSrc.y, BeginY, EndY);

				if(Min == FILTER_NEAREST)
				{
					int const MiddleX = (BeginX + EndX - 1) / 2;
					int const MiddleY = (BeginY + EndY - 1) / 2;
					texel_type const Texel = Fetch(Texture, extent_type(MiddleX, MiddleY), Layer, Face, Level);
					Write(Texture, extent_type(i, j), Layer, Face, Level + 1, Texel);
				}
				else
				{
					accum_type Accum(0);
					int Count = 0;
					for(int y = BeginY; y < EndY; ++y)
					for(int x = BeginX; x < EndX; ++x)
					{
						Accum += accum_type(Fetch(Texture, extent_type(x, y), Layer, Face, Level));
						++Count;
					}

					Write(Texture, extent_type(i, j), Layer, Face, Level + 1,
						mipmap_reduce<sampler_value_type, texel_type>(Accum, Count));
				}
			}
		}
	}

	template <typename texture_type, typename sampler_value_type, typename fetch_func, typename write_func, typename normalized_type, typename texel_type>
	inline void generate_mipmaps_3d
	(
		texture_type & Texture, fetch_func Fetch, write_func Write,
		typename texture_type::size_type BaseLayer, typename texture_type::size_type MaxLayer,
		typename texture_type::size_type BaseFace, typename texture_type::size_type MaxFace,
		typename texture_type::size_type BaseLevel, typename texture_type::size_type MaxLevel,
		filter Min
	)
	{
		typedef typename texture_type::extent_type extent_type;
		typedef typename texture_type::size_type size_type;
		typedef typename extent_type::value_type component_type;
		typedef typename mipmap_accumulator<sampler_value_type, texel_type>::type accum_type;

		for(size_type Layer = BaseLayer; Layer <= MaxLayer; ++Layer)
		for(size_type Face = BaseFace; Face <= MaxFace; ++Face)
		for(size_type Level = BaseLevel; Level < MaxLevel; ++Level)
		{
			extent_type const ExtentSrc = Texture.extent(Level);
			extent_type const ExtentDst = Texture.extent(Level + 1);

			for(component_type k = 0; k < ExtentDst.z; ++k)
			for(component_type j = 0; j < ExtentDst.y; ++j)
			for(component_type i = 0; i < ExtentDst.x; ++i)
			{
				int BeginX = 0, EndX = 0;
				int BeginY = 0, EndY = 0;
				int BeginZ = 0, EndZ = 0;
				mipmap_source_range(i, ExtentDst.x, ExtentSrc.x, BeginX, EndX);
				mipmap_source_range(j, ExtentDst.y, ExtentSrc.y, BeginY, EndY);
				mipmap_source_range(k, ExtentDst.z, ExtentSrc.z, BeginZ, EndZ);

				if(Min == FILTER_NEAREST)
				{
					int const MiddleX = (BeginX + EndX - 1) / 2;
					int const MiddleY = (BeginY + EndY - 1) / 2;
					int const MiddleZ = (BeginZ + EndZ - 1) / 2;
					texel_type const Texel = Fetch(Texture, extent_type(MiddleX, MiddleY, MiddleZ), Layer, Face, Level);
					Write(Texture, extent_type(i, j, k), Layer, Face, Level + 1, Texel);
				}
				else
				{
					accum_type Accum(0);
					int Count = 0;
					for(int z = BeginZ; z < EndZ; ++z)
					for(int y = BeginY; y < EndY; ++y)
					for(int x = BeginX; x < EndX; ++x)
					{
						Accum += accum_type(Fetch(Texture, extent_type(x, y, z), Layer, Face, Level));
						++Count;
					}

					Write(Texture, extent_type(i, j, k), Layer, Face, Level + 1,
						mipmap_reduce<sampler_value_type, texel_type>(Accum, Count));
				}
			}
		}
	}
}//namespace detail
}//namespace gli
