/// @brief Include to use texture component swizzling helpers, including missing channel (default value) semantics.
/// @file gli/core/swizzle.hpp

#pragma once

#include "../format.hpp"
#include "../type.hpp"
#include <type_traits>

namespace gli
{
namespace detail
{
	/// Evaluate whether a swizzle description only remaps existing channels in their natural order.
	/// When this is the case, a swizzle is a no-op on the storage and the fast paths can be used.
	inline bool is_identity_swizzle(swizzles const& Swizzles)
	{
		return Swizzles.r == SWIZZLE_RED
			&& Swizzles.g == SWIZZLE_GREEN
			&& Swizzles.b == SWIZZLE_BLUE
			&& Swizzles.a == SWIZZLE_ALPHA;
	}

	/// Compute the custom swizzle a new texture view has to store so that its effective swizzle
	/// equals EffectiveSwizzle once resolved against NewFormatSwizzle. This keeps the swizzle
	/// semantics across views without applying a swizzle twice.
	inline swizzles view_swizzle(swizzles const& EffectiveSwizzle, swizzles const& NewFormatSwizzle)
	{
		swizzles Result(SWIZZLE_ZERO);
		for(int Component = 0; Component < 4; ++Component)
		{
			swizzle const Source = EffectiveSwizzle[Component];
			if(!is_channel(Source))
			{
				// Constants are expressed directly
				Result[Component] = Source;
				continue;
			}

			// Find the channel of the new format that maps to the required source channel
			bool Found = false;
			for(int Channel = SWIZZLE_CHANNEL_FIRST; Channel <= SWIZZLE_CHANNEL_LAST; ++Channel)
			{
				if(NewFormatSwizzle[Channel] == Source)
				{
					Result[Component] = static_cast<swizzle>(Channel);
					Found = true;
					break;
				}
			}

			// The required channel does not exist in the new format: fall back to its default value
			if(!Found)
				Result[Component] = (Source == SWIZZLE_ALPHA) ? SWIZZLE_ONE : SWIZZLE_ZERO;
		}
		return Result;
	}

	// Scalar texels (packed formats exposed as a single value) only own the red channel.

	template <typename gen_type>
	inline gen_type swizzle_scalar(gen_type const& Texel, swizzles const& Swizzles)
	{
		swizzle const Source = Swizzles[0];
		switch(Source)
		{
		case SWIZZLE_ZERO:
			return static_cast<gen_type>(0);
		case SWIZZLE_ONE:
			return static_cast<gen_type>(1);
		default:
			GLI_ASSERT(is_channel(Source));
			return Source == SWIZZLE_RED ? Texel : (Source == SWIZZLE_ALPHA ? static_cast<gen_type>(1) : static_cast<gen_type>(0));
		}
	}

	// A scalar storage exposes a single component, so the texel replaces that component as a
	// whole. Constant-only swizzles have no writable target, but store() overwrites the whole
	// texel anyway; default channels are synthesized on read and never occupy separate storage,
	// so they cannot leak into any other view.
	template <typename gen_type>
	inline gen_type unswizzle_scalar(gen_type const& Texel, swizzles const&)
	{
		return Texel;
	}

	/// Apply a swizzle to a vector texel.
	/// SWIZZLE_ZERO and SWIZZLE_ONE synthesize the OpenGL/Vulkan default channel values (0 and 1
	/// in the domain of the texel type) while channel swizzles select a component of the source
	/// texel. Repeated channels (e.g. R, R, R, 1) and any combination of swizzles are supported.
	template <typename gen_type>
	inline gen_type swizzle_vector(gen_type const& Texel, swizzles const& Swizzles)
	{
		typedef typename gen_type::value_type value_type;

		gen_type Result;
		for(typename gen_type::length_type Component = 0; Component < Texel.length(); ++Component)
		{
			swizzle const Source = Swizzles[Component];
			switch(Source)
			{
			case SWIZZLE_ZERO:
				Result[Component] = static_cast<value_type>(0);
				break;
			case SWIZZLE_ONE:
				Result[Component] = static_cast<value_type>(1);
				break;
			default:
				// A channel that is absent from the actual storage is exposed as its default value
				GLI_ASSERT(is_channel(Source));
				Result[Component] = static_cast<typename gen_type::length_type>(Source) < Texel.length()
					? Texel[Source]
					: (Source == SWIZZLE_ALPHA ? static_cast<value_type>(1) : static_cast<value_type>(0));
				break;
			}
		}
		return Result;
	}

	/// Gather the storage components that have to be written for a swizzled store.
	/// Components targeting SWIZZLE_ZERO or SWIZZLE_ONE are skipped so that default channels
	/// never pollute the underlying storage: absent channels keep their previous value.
	template <typename gen_type>
	inline gen_type unswizzle_vector(gen_type const& Texel, swizzles const& Swizzles)
	{
		gen_type Result = Texel;
		for(typename gen_type::length_type Component = 0; Component < Texel.length(); ++Component)
		{
			swizzle const Source = Swizzles[Component];
			if(!is_channel(Source))
				continue;

			typename gen_type::length_type const SourceIndex = static_cast<typename gen_type::length_type>(Source);
			// Channels that do not exist in the storage cannot be written: keep the texel value untouched.
			if(SourceIndex < Texel.length())
				Result[SourceIndex] = Texel[Component];
		}
		return Result;
	}

	// Dispatch between scalar and vector texel types.

	template <typename gen_type>
	inline gen_type swizzle_texel(gen_type const& Texel, swizzles const& Swizzles,
		typename std::enable_if<std::is_scalar<gen_type>::value>::type* = 0)
	{
		return swizzle_scalar(Texel, Swizzles);
	}

	template <typename gen_type>
	inline gen_type swizzle_texel(gen_type const& Texel, swizzles const& Swizzles,
		typename std::enable_if<!std::is_scalar<gen_type>::value>::type* = 0)
	{
		return swizzle_vector(Texel, Swizzles);
	}

	template <typename gen_type>
	inline gen_type unswizzle_texel(gen_type const& Texel, swizzles const& Swizzles,
		typename std::enable_if<std::is_scalar<gen_type>::value>::type* = 0)
	{
		return unswizzle_scalar(Texel, Swizzles);
	}

	template <typename gen_type>
	inline gen_type unswizzle_texel(gen_type const& Texel, swizzles const& Swizzles,
		typename std::enable_if<!std::is_scalar<gen_type>::value>::type* = 0)
	{
		return unswizzle_vector(Texel, Swizzles);
	}

	/// Apply a swizzle to a four component texel expressed in the sampler domain (vec4).
	/// Zero and one defaults are evaluated in the sampler domain, matching API texture swizzling.
	template <typename T, qualifier P>
	inline vec<4, T, P> swizzle_fetch(vec<4, T, P> const& Texel, swizzles const& Swizzles)
	{
		vec<4, T, P> Result;
		for(length_t Component = 0; Component < 4; ++Component)
		{
			swizzle const Source = Swizzles[Component];
			switch(Source)
			{
			case SWIZZLE_ZERO:
				Result[Component] = static_cast<T>(0);
				break;
			case SWIZZLE_ONE:
				Result[Component] = static_cast<T>(1);
				break;
			default:
				GLI_ASSERT(is_channel(Source) && static_cast<length_t>(Source) < 4);
				Result[Component] = Texel[Source];
				break;
			}
		}
		return Result;
	}

	/// Prepare a four component texel for a swizzled write in the sampler domain.
	/// Default channels (zero/one) are not written back to the storage.
	template <typename T, qualifier P>
	inline vec<4, T, P> swizzle_write(vec<4, T, P> const& Texel, swizzles const& Swizzles)
	{
		vec<4, T, P> Result = Texel;
		for(length_t Component = 0; Component < 4; ++Component)
		{
			swizzle const Source = Swizzles[Component];
			if(!is_channel(Source))
				continue;

			GLI_ASSERT(static_cast<length_t>(Source) < 4);
			Result[Source] = Texel[Component];
		}
		return Result;
	}
}//namespace detail
}//namespace gli
