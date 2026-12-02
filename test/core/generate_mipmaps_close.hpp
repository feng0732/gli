#pragma once

#include <gli/type.hpp>
#include <limits>
#include <type_traits>

namespace generate_mipmaps
{
	namespace detail
	{
		/// Detect glm vector types, which expose a static length() member, as opposed to
		/// scalar packed texel types (e.g. std::uint16_t / std::uint32_t).
		template <typename genType>
		struct has_static_length
		{
		private:
			template <typename U>
			static auto test(int) -> decltype(U::length(), std::true_type());

			template <typename>
			static std::false_type test(...);

		public:
			static bool const value = decltype(test<genType>(0))::value;
		};

		/// Floating point component: averaging in normalized space must round-trip exactly.
		template <typename value_type>
		bool component_close(value_type Value, value_type Color, std::true_type)
		{
			return Value == Color;
		}

		/// Integer component: tolerate a single quantized unit introduced by the
		/// normalize -> filter -> re-scale round trip.
		template <typename value_type>
		bool component_close(value_type Value, value_type Color, std::false_type)
		{
			typedef typename std::make_signed<value_type>::type signed_type;
			signed_type const Diff = static_cast<signed_type>(Value) - static_cast<signed_type>(Color);
			return Diff >= -1 && Diff <= 1;
		}

		template <typename value_type>
		bool component_close(value_type Value, value_type Color)
		{
			return component_close(Value, Color,
				std::integral_constant<bool, std::numeric_limits<value_type>::is_iec559>());
		}

		/// glm vector texels: compare component by component.
		template <typename genType>
		bool close_to_color(genType const & Value, genType const & Color, std::true_type)
		{
			for(gli::length_t Component = 0; Component < genType::length(); ++Component)
			{
				if(!component_close(Value[Component], Color[Component]))
					return false;
			}
			return true;
		}

		/// Scalar (packed) texels: compare the single value directly.
		template <typename genType>
		bool close_to_color(genType const & Value, genType const & Color, std::false_type)
		{
			return component_close(Value, Color);
		}
	}//namespace detail

	/// Compare a downsampled texel against the uniform source color.
	/// Floating point formats must round-trip exactly, while integer and normalized
	/// formats tolerate a single quantized unit because averaging goes through a
	/// normalize -> filter -> re-scale round trip (e.g. 127/255 stored in float32
	/// truncates back to 126 when re-quantized to uint8).
	template <typename genType>
	bool close_to_color(genType const & Value, genType const & Color)
	{
		return detail::close_to_color(Value, Color,
			std::integral_constant<bool, detail::has_static_length<genType>::value>());
	}
}//namespace generate_mipmaps
