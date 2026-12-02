#include <gli/gli.hpp>
#include <gli/sampler2d.hpp>
#include <gli/view.hpp>
#include <gli/duplicate.hpp>
#include <gli/convert.hpp>
#include <glm/gtc/epsilon.hpp>
#include <cstring>
#include <cmath>

namespace
{
	bool close(float A, float B, float Epsilon = 0.01f)
	{
		return std::fabs(A - B) <= Epsilon;
	}

	template <typename vec_type>
	bool same(vec_type const& A, vec_type const& B)
	{
		for(typename vec_type::length_type I = 0; I < A.length(); ++I)
		{
			if(!(A[I] == B[I]))
				return false;
		}
		return true;
	}
}

namespace direct_rgba
{
	int run()
	{
		int Error(0);

		// Channel reordering on the direct load/store path
		gli::texture2d Texture(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(1), 1,
			gli::swizzles(gli::SWIZZLE_BLUE, gli::SWIZZLE_GREEN, gli::SWIZZLE_RED, gli::SWIZZLE_ALPHA));

		Texture.store<glm::u8vec4>(gli::texture2d::extent_type(0), 0, glm::u8vec4(10, 20, 30, 40));

		// The store routes the presented channels back to their physical storage positions:
		// presented red (10) comes from physical blue, presented blue (30) from physical red.
		glm::u8vec4 const Raw = Texture.load_raw<glm::u8vec4>(gli::texture2d::extent_type(0), 0);
		Error += (same(Raw, glm::u8vec4(30, 20, 10, 40))) ? 0 : 1;

		// A swizzled load presents the texel in the declared order (round trip identity)
		glm::u8vec4 const Loaded = Texture.load<glm::u8vec4>(gli::texture2d::extent_type(0), 0);
		Error += (same(Loaded, glm::u8vec4(10, 20, 30, 40))) ? 0 : 1;

		// Storing the presented value again leaves the storage stable
		Texture.store<glm::u8vec4>(gli::texture2d::extent_type(0), 0, Loaded);
		glm::u8vec4 const RoundTrip = Texture.load_raw<glm::u8vec4>(gli::texture2d::extent_type(0), 0);
		Error += (same(RoundTrip, glm::u8vec4(30, 20, 10, 40))) ? 0 : 1;

		return Error;
	}
}//namespace direct_rgba

namespace constants
{
	int run()
	{
		int Error(0);

		// Explicit zero and one constants mixed with channel selections
		gli::texture2d Texture(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(1), 1,
			gli::swizzles(gli::SWIZZLE_ZERO, gli::SWIZZLE_ONE, gli::SWIZZLE_RED, gli::SWIZZLE_GREEN));

		Texture.store<glm::u8vec4>(gli::texture2d::extent_type(0), 0, glm::u8vec4(10, 20, 30, 40));

		// The presented component selected by swizzle entry R (component 2, value 30) is routed
		// onto physical red, and the one selected by G (component 3, value 40) onto physical green.
		// The constant outputs never write a 0 or a 1 into the storage.
		glm::u8vec4 const Raw = Texture.load_raw<glm::u8vec4>(gli::texture2d::extent_type(0), 0);
		Error += (Raw.x == 30) ? 0 : 1;
		Error += (Raw.y == 40) ? 0 : 1;

		// On load the constant channels are synthesized in the sampler domain
		glm::u8vec4 const Loaded = Texture.load<glm::u8vec4>(gli::texture2d::extent_type(0), 0);
		Error += (same(Loaded, glm::u8vec4(0, 1, 30, 40))) ? 0 : 1;

		return Error;
	}
}//namespace constants

namespace repeated_channels
{
	int run()
	{
		int Error(0);

		// Repeated channel: R, R, R, 1
		gli::texture2d Texture(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(1), 1,
			gli::swizzles(gli::SWIZZLE_RED, gli::SWIZZLE_RED, gli::SWIZZLE_RED, gli::SWIZZLE_ONE));

		Texture.store<glm::u8vec4>(gli::texture2d::extent_type(0), 0, glm::u8vec4(10, 20, 30, 40));
		glm::u8vec4 const Loaded = Texture.load<glm::u8vec4>(gli::texture2d::extent_type(0), 0);
		Error += (same(Loaded, glm::u8vec4(30, 30, 30, 1))) ? 0 : 1;

		// All three presented red selections write the single physical red channel; the last
		// presented red (component 2, value 30) wins, and the constant one never touches storage.
		glm::u8vec4 const Raw = Texture.load_raw<glm::u8vec4>(gli::texture2d::extent_type(0), 0);
		Error += (Raw.x == 30) ? 0 : 1;
		Error += (Raw.w == 40) ? 0 : 1;

		// Round trip: re-presenting the loaded value keeps the physical red channel stable
		Texture.store<glm::u8vec4>(gli::texture2d::extent_type(0), 0, Loaded);
		Error += (Texture.load_raw<glm::u8vec4>(gli::texture2d::extent_type(0), 0).x == 30) ? 0 : 1;

		return Error;
	}
}//namespace repeated_channels

namespace missing_channels
{
	int run()
	{
		int Error(0);

		// R8 only stores red; G/B are absent and default to zero, A defaults to one
		gli::texture2d Texture(gli::FORMAT_R8_UNORM_PACK8, gli::texture2d::extent_type(1), 1);

		Error += glm::all(glm::equal(Texture.swizzles(), gli::swizzles(gli::SWIZZLE_RED, gli::SWIZZLE_ZERO, gli::SWIZZLE_ZERO, gli::SWIZZLE_ONE))) ? 0 : 1;

		Texture.store<glm::u8vec1>(gli::texture2d::extent_type(0), 0, glm::u8vec1(77));
		Error += (same(Texture.load<glm::u8vec1>(gli::texture2d::extent_type(0), 0), glm::u8vec1(77))) ? 0 : 1;

		// The sampler path exposes the default values of the missing channels
		gli::fsampler2D Sampler(Texture, gli::WRAP_CLAMP_TO_EDGE, gli::FILTER_NEAREST, gli::FILTER_NEAREST, glm::vec4(0));
		glm::vec4 const Texel = Sampler.texel_fetch(gli::texture2d::extent_type(0), 0);

		Error += close(Texel.x, 77.0f / 255.0f, 0.001f) ? 0 : 1;
		Error += (Texel.y == 0.0f) ? 0 : 1;
		Error += (Texel.z == 0.0f) ? 0 : 1;
		Error += (Texel.w == 1.0f) ? 0 : 1;

		return Error;
	}
}//namespace missing_channels

namespace store_no_pollution
{
	int run()
	{
		int Error(0);

		// A write through a swizzled view must only touch the channels that exist in the storage.
		gli::texture2d Texture(gli::FORMAT_R8_UNORM_PACK8, gli::texture2d::extent_type(2), 1);
		Texture.clear(glm::u8vec1(99));

		gli::fsampler2D Sampler(Texture, gli::WRAP_CLAMP_TO_EDGE, gli::FILTER_NEAREST, gli::FILTER_NEAREST, glm::vec4(0));
		// G, B and A target zero/one constants: they must not be written anywhere
		Sampler.texel_write(gli::texture2d::extent_type(0), 0, glm::vec4(0.25f, 0.75f, 0.5f, 0.125f));

		glm::u8vec1 const Stored = Texture.load_raw<glm::u8vec1>(gli::texture2d::extent_type(0), 0);
		Error += (Stored.x > 60 && Stored.x < 68) ? 0 : 1;

		// The neighboring texel is untouched
		Error += (same(Texture.load_raw<glm::u8vec1>(gli::texture2d::extent_type(1), 0), glm::u8vec1(99))) ? 0 : 1;

		// The fetched texel still reports the default values for the missing channels
		glm::vec4 const Fetched = Sampler.texel_fetch(gli::texture2d::extent_type(0), 0);
		Error += close(Fetched.x, 0.25f, 0.01f) ? 0 : 1;
		Error += (Fetched.y == 0.0f && Fetched.z == 0.0f && Fetched.w == 1.0f) ? 0 : 1;

		return Error;
	}
}//namespace store_no_pollution

namespace view_independence
{
	int run()
	{
		int Error(0);

		gli::texture2d Texture(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(1), 1);
		Texture.store<glm::u8vec4>(gli::texture2d::extent_type(0), 0, glm::u8vec4(10, 20, 30, 40));

		// Two views share the same storage but carry their own swizzle description
		gli::texture IdentityView = gli::view(Texture);
		gli::texture SwizzledView(
			Texture, Texture.target(), Texture.format(),
			Texture.base_layer(), Texture.max_layer(),
			Texture.base_face(), Texture.max_face(),
			Texture.base_level(), Texture.max_level(),
			gli::swizzles(gli::SWIZZLE_BLUE, gli::SWIZZLE_GREEN, gli::SWIZZLE_RED, gli::SWIZZLE_ALPHA));

		Error += glm::all(glm::equal(IdentityView.swizzles(), gli::swizzles(gli::SWIZZLE_RED, gli::SWIZZLE_GREEN, gli::SWIZZLE_BLUE, gli::SWIZZLE_ALPHA))) ? 0 : 1;
		Error += glm::all(glm::equal(SwizzledView.swizzles(), gli::swizzles(gli::SWIZZLE_BLUE, gli::SWIZZLE_GREEN, gli::SWIZZLE_RED, gli::SWIZZLE_ALPHA))) ? 0 : 1;

		// The storage is shared and is not modified by the swizzle of either view
		Error += (IdentityView.data() == SwizzledView.data()) ? 0 : 1;
		Error += (memcmp(IdentityView.data(), SwizzledView.data(), IdentityView.size()) == 0) ? 0 : 1;

		// A format reinterpretation keeps the effective swizzle semantics
		gli::texture Reinterpreted = gli::view(Texture, gli::FORMAT_RGBA8_USCALED_PACK8);
		Error += glm::all(glm::equal(Reinterpreted.swizzles(), gli::swizzles(gli::SWIZZLE_RED, gli::SWIZZLE_GREEN, gli::SWIZZLE_BLUE, gli::SWIZZLE_ALPHA))) ? 0 : 1;

		// Swizzling one view does not change what the other view reads from storage
		glm::u8vec4 const FromIdentity = IdentityView.load<glm::u8vec4>(gli::texture::extent_type(0, 0, 0), 0, 0, 0);
		glm::u8vec4 const FromSwizzled = SwizzledView.load<glm::u8vec4>(gli::texture::extent_type(0, 0, 0), 0, 0, 0);
		Error += (same(FromIdentity, glm::u8vec4(10, 20, 30, 40))) ? 0 : 1;
		Error += (same(FromSwizzled, glm::u8vec4(30, 20, 10, 40))) ? 0 : 1;

		return Error;
	}
}//namespace view_independence

namespace sampler_path
{
	int run()
	{
		int Error(0);

		gli::texture2d Texture(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(1), 1,
			gli::swizzles(gli::SWIZZLE_ALPHA, gli::SWIZZLE_BLUE, gli::SWIZZLE_GREEN, gli::SWIZZLE_RED));
		Texture.clear(glm::u8vec4(10, 32, 96, 200));

		gli::fsampler2D Sampler(Texture, gli::WRAP_CLAMP_TO_EDGE, gli::FILTER_NEAREST, gli::FILTER_NEAREST, glm::vec4(0));
		glm::vec4 const Texel = Sampler.texel_fetch(gli::texture2d::extent_type(0), 0);

		Error += close(Texel.x, 200.0f / 255.0f) ? 0 : 1;
		Error += close(Texel.y, 96.0f / 255.0f) ? 0 : 1;
		Error += close(Texel.z, 32.0f / 255.0f) ? 0 : 1;
		Error += close(Texel.w, 10.0f / 255.0f) ? 0 : 1;

		// Write back through the swizzled sampler and check the storage ordering
		Sampler.texel_write(gli::texture2d::extent_type(0), 0, glm::vec4(0.1f, 0.2f, 0.3f, 0.4f));
		glm::u8vec4 const Raw = Texture.load_raw<glm::u8vec4>(gli::texture2d::extent_type(0), 0);
		Error += close(float(Raw.x) / 255.0f, 0.4f) ? 0 : 1;
		Error += close(float(Raw.y) / 255.0f, 0.3f) ? 0 : 1;
		Error += close(float(Raw.z) / 255.0f, 0.2f) ? 0 : 1;
		Error += close(float(Raw.w) / 255.0f, 0.1f) ? 0 : 1;

		return Error;
	}
}//namespace sampler_path

namespace convert_path
{
	int run()
	{
		int Error(0);

		gli::texture2d Source(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(1), 1,
			gli::swizzles(gli::SWIZZLE_BLUE, gli::SWIZZLE_GREEN, gli::SWIZZLE_RED, gli::SWIZZLE_ONE));
		Source.clear(glm::u8vec4(10, 20, 30, 40));

		gli::texture2d Converted(gli::convert(Source, gli::FORMAT_RGBA32_SFLOAT_PACK32));

		// The swizzle travels with the conversion
		Error += (Converted.swizzles() == Source.swizzles()) ? 0 : 1;

		gli::fsampler2D SourceSampler(Source, gli::WRAP_CLAMP_TO_EDGE, gli::FILTER_NEAREST, gli::FILTER_NEAREST, glm::vec4(0));
		gli::fsampler2D ConvertedSampler(Converted, gli::WRAP_CLAMP_TO_EDGE, gli::FILTER_NEAREST, gli::FILTER_NEAREST, glm::vec4(0));

		glm::vec4 const A = SourceSampler.texel_fetch(gli::texture2d::extent_type(0), 0);
		glm::vec4 const B = ConvertedSampler.texel_fetch(gli::texture2d::extent_type(0), 0);
		Error += (close(A.x, B.x) && close(A.y, B.y) && close(A.z, B.z) && close(A.w, B.w)) ? 0 : 1;
		Error += (A.w == 1.0f) ? 0 : 1;

		return Error;
	}
}//namespace convert_path

namespace narrow_vector
{
	int run()
	{
		int Error(0);

		// A two component storage referenced by a swizzle that names channels beyond its length.
		// The boundary behavior must fall back to the default values instead of reading out of bounds.
		gli::texture2d Texture(gli::FORMAT_RG8_UNORM_PACK8, gli::texture2d::extent_type(1), 1,
			gli::swizzles(gli::SWIZZLE_GREEN, gli::SWIZZLE_RED, gli::SWIZZLE_BLUE, gli::SWIZZLE_ALPHA));

		Texture.store<glm::u8vec2>(gli::texture2d::extent_type(0), 0, glm::u8vec2(15, 47));
		glm::u8vec2 const Loaded = Texture.load<glm::u8vec2>(gli::texture2d::extent_type(0), 0);
		// A two component texel only resolves the first two swizzle entries (G then R)
		Error += (same(Loaded, glm::u8vec2(15, 47))) ? 0 : 1;

		// The sampler view evaluates the missing channels as zero/one
		gli::fsampler2D Sampler(Texture, gli::WRAP_CLAMP_TO_EDGE, gli::FILTER_NEAREST, gli::FILTER_NEAREST, glm::vec4(0));
		glm::vec4 const Texel = Sampler.texel_fetch(gli::texture2d::extent_type(0), 0);
		Error += close(Texel.x, 15.0f / 255.0f, 0.001f) ? 0 : 1;
		Error += close(Texel.y, 47.0f / 255.0f, 0.001f) ? 0 : 1;
		Error += (Texel.z == 0.0f) ? 0 : 1;
		Error += (Texel.w == 1.0f) ? 0 : 1;

		return Error;
	}
}//namespace narrow_vector

namespace scalar_storage
{
	int run()
	{
		int Error(0);

		// Scalar storage (single packed value) keeps its value when the red channel is selected
		gli::texture2d Texture(gli::FORMAT_R32_UINT_PACK32, gli::texture2d::extent_type(1), 1);
		Texture.store<glm::uint32>(gli::texture2d::extent_type(0), 0, 1234u);
		Error += (Texture.load<glm::uint32>(gli::texture2d::extent_type(0), 0) == 1234u) ? 0 : 1;

		// A custom swizzle producing a constant from a scalar storage
		gli::texture2d ConstantTexture(gli::FORMAT_R32_UINT_PACK32, gli::texture2d::extent_type(1), 1,
			gli::swizzles(gli::SWIZZLE_ZERO, gli::SWIZZLE_ONE, gli::SWIZZLE_ZERO, gli::SWIZZLE_ONE));
		ConstantTexture.store<glm::uint32>(gli::texture2d::extent_type(0), 0, 1234u);
		Error += (ConstantTexture.load<glm::uint32>(gli::texture2d::extent_type(0), 0) == 0u) ? 0 : 1;

		return Error;
	}
}//namespace scalar_storage

namespace in_place_swizzle
{
	int run()
	{
		int Error(0);

		// The in-place swizzle now supports zero/one constants and missing channels too
		gli::texture2d Texture(gli::FORMAT_R8_UNORM_PACK8, gli::texture2d::extent_type(1), 1);
		Texture.store<glm::u8vec1>(gli::texture2d::extent_type(0), 0, glm::u8vec1(55));
		Texture.swizzle<glm::u8vec1>(gli::swizzles(gli::SWIZZLE_ONE, gli::SWIZZLE_ZERO, gli::SWIZZLE_ZERO, gli::SWIZZLE_RED));
		Error += (same(Texture.load_raw<glm::u8vec1>(gli::texture2d::extent_type(0), 0), glm::u8vec1(1))) ? 0 : 1;

		return Error;
	}
}//namespace in_place_swizzle

namespace duplicate_swizzle
{
	int run()
	{
		int Error(0);

		gli::texture2d Texture(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(1), 1,
			gli::swizzles(gli::SWIZZLE_BLUE, gli::SWIZZLE_GREEN, gli::SWIZZLE_RED, gli::SWIZZLE_ALPHA));
		Texture.clear(glm::u8vec4(1, 2, 3, 4));

		gli::texture2d Copy(gli::duplicate(Texture));
		Error += (Copy.swizzles() == Texture.swizzles()) ? 0 : 1;
		Error += (Copy == Texture) ? 0 : 1;

		return Error;
	}
}//namespace duplicate_swizzle

int main()
{
	int Error(0);

	Error += direct_rgba::run();
	Error += constants::run();
	Error += repeated_channels::run();
	Error += missing_channels::run();
	Error += store_no_pollution::run();
	Error += view_independence::run();
	Error += sampler_path::run();
	Error += convert_path::run();
	Error += narrow_vector::run();
	Error += scalar_storage::run();
	Error += in_place_swizzle::run();
	Error += duplicate_swizzle::run();

	GLI_ASSERT(!Error);

	return Error;
}
