#include <gli/view.hpp>
#include <gli/duplicate.hpp>
#include <gli/levels.hpp>
#include <gli/comparison.hpp>
#include <gli/sampler2d_array.hpp>

namespace dim
{
	int test_view1D
	(
		std::vector<gli::format> const & Formats,
		gli::texture1d::extent_type const & TextureSize
	)
	{
		int Error(0);

		for(std::size_t i = 0; i < Formats.size(); ++i)
		{
			gli::texture1d TextureA(Formats[i], TextureSize);
			gli::texture1d TextureViewA(gli::view(
				TextureA, TextureA.base_level(), TextureA.max_level()));

			Error += TextureA == TextureViewA ? 0 : 1;

			gli::texture1d TextureViewC(gli::view(
				TextureA, TextureA.base_level(), TextureA.max_level()));

			Error += TextureA == TextureViewC ? 0 : 1;
			Error += TextureViewA == TextureViewC ? 0 : 1;

			gli::texture1d TextureB(Formats[i], TextureSize / gli::texture1d::extent_type(2));
			gli::texture1d TextureViewB(gli::view(
				TextureA, TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureB == TextureViewB ? 0 : 1;

			gli::texture1d TextureViewD(gli::view(
				TextureA, TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureB == TextureViewD ? 0 : 1;
			Error += TextureViewB == TextureViewD ? 0 : 1;

			gli::texture1d TextureD(gli::view(
				TextureA, 1, 3));

			Error += TextureA[1] == TextureD[0] ? 0 : 1;
			Error += TextureA[2] == TextureD[1] ? 0 : 1;

			gli::texture1d TextureE(gli::view(
				TextureD, 1, 1));

			Error += TextureE[0] == TextureD[1] ? 0 : 1;
			Error += TextureE[0] == TextureA[2] ? 0 : 1;
		}

		return Error;
	}

	int test_view1DArray
	(
		std::vector<gli::format> const & Formats,
		gli::texture1d_array::extent_type const & TextureSize
	)
	{
		int Error(0);

		for(std::size_t i = 0; i < Formats.size(); ++i)
		{
			gli::texture1d_array TextureA(Formats[i], TextureSize, gli::texture1d_array::size_type(4));

			gli::texture1d_array TextureViewA(gli::view(
				TextureA,
				TextureA.base_layer(), TextureA.max_layer(),
				TextureA.base_level(), TextureA.max_level()));

			Error += TextureA == TextureViewA ? 0 : 1;

			gli::texture1d_array TextureViewC(gli::view(
				TextureA,
				TextureA.base_layer(), TextureA.max_layer(),
				TextureA.base_level(), TextureA.max_level()));
		
			Error += TextureA == TextureViewC ? 0 : 1;
			Error += TextureViewC == TextureViewA ? 0 : 1;

			gli::texture1d_array TextureB(
				Formats[i], TextureSize / gli::texture1d_array::extent_type(2), gli::texture1d_array::size_type(4));

			Error += TextureA != TextureB ? 0 : 1;

			gli::texture1d_array TextureViewB(gli::view(
				TextureA,
				TextureA.base_layer(), TextureA.max_layer(),
				TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureA != TextureViewB ? 0 : 1;
			Error += TextureB == TextureViewB ? 0 : 1;

			gli::texture1d_array TextureViewD(gli::view(
				TextureA,
				TextureA.base_layer(), TextureA.max_layer(),
				TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureViewD == TextureViewB ? 0 : 1;

			gli::texture1d_array TextureD(gli::view(
				TextureA, 0, TextureA.layers() -1, 1, 3));

			Error += TextureA[0][1] == TextureD[0][0] ? 0 : 1;
			Error += TextureA[0][2] == TextureD[0][1] ? 0 : 1;

			gli::texture1d_array TextureE(gli::view(
				TextureD, 0, TextureD.layers() -1, 0, TextureD.levels() - 1));

			Error += TextureE == TextureD ? 0 : 1;
			Error += TextureE[0] == TextureD[0] ? 0 : 1;

			gli::texture1d_array TextureF(gli::view(
				TextureE, 1, 3, 0, TextureE.levels() - 1));

			Error += TextureF[0] == TextureD[1] ? 0 : 1;
			Error += TextureF[0] == TextureE[1] ? 0 : 1;
		}

		return Error;
	}

	int test_view2D
	(
		std::vector<gli::format> const & Formats,
		gli::texture2d::extent_type const & TextureSize
	)
	{
		int Error(0);

		for(std::size_t i = 0; i < Formats.size(); ++i)
		{
			gli::texture2d TextureA(Formats[i], TextureSize, gli::levels(TextureSize));

			for(std::size_t Index = 0; Index < TextureA.size(); ++Index)
				*(TextureA.data<gli::byte>() + Index) = gli::byte(Index);

			gli::texture2d TextureViewA(gli::view(
				TextureA, TextureA.base_level(), TextureA.max_level()));

			Error += TextureA == TextureViewA ? 0 : 1;

			gli::texture2d TextureD(
				gli::view(TextureA, 1, 3));

			Error += TextureA[1] == TextureD[0] ? 0 : 1;
			Error += TextureA[2] == TextureD[1] ? 0 : 1;

			gli::texture2d TextureE(TextureD, 1, 1);

			Error += TextureE[0] == TextureD[1] ? 0 : 1;
			Error += TextureE[0] == TextureA[2] ? 0 : 1;

			gli::texture2d TextureViewB(gli::view(
				TextureA,
				TextureA.base_level() + 1, TextureA.max_level()));

			gli::texture2d TextureViewD(gli::view(
				TextureA,
				TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureViewD == TextureViewB ? 0 : 1;
		}

		return Error;
	}

	int test_view2DArray
	(
		std::vector<gli::format> const & Formats,
		gli::texture2d_array::extent_type const & TextureSize
	)
	{
		int Error(0);

		for(std::size_t i = 0; i < Formats.size(); ++i)
		{
			gli::texture2d_array TextureA(Formats[i], TextureSize, 4);

			gli::texture2d_array TextureViewA(gli::view(
				TextureA,
				TextureA.base_layer(), TextureA.max_layer(),
				TextureA.base_level(), TextureA.max_level()));

			Error += TextureA == TextureViewA ? 0 : 1;

			gli::texture2d_array TextureB(Formats[i], TextureSize / gli::texture2d_array::extent_type(2), 4);

			gli::texture2d_array TextureViewB(gli::view(
				TextureA,
				TextureA.base_layer(), TextureA.max_layer(),
				TextureA.base_level() + 1, TextureA.max_level()));

			gli::texture2d_array TextureViewD(gli::view(
				TextureA,
				TextureA.base_layer(), TextureA.max_layer(),
				TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureViewB == TextureViewD ? 0 : 1;
			Error += TextureB == TextureViewB ? 0 : 1;

			gli::texture2d_array TextureD(gli::view(
				TextureA, 0, TextureA.layers() -1, 1, 3));

			Error += TextureA[0][1] == TextureD[0][0] ? 0 : 1;
			Error += TextureA[0][2] == TextureD[0][1] ? 0 : 1;

			gli::texture2d_array TextureE(gli::view(
				TextureD, 0, TextureD.layers() -1, 0, TextureD.levels() - 1));

			Error += TextureE == TextureD ? 0 : 1;
			Error += TextureE[0] == TextureD[0] ? 0 : 1;

			gli::texture2d_array TextureF(gli::view(
				TextureE, 1, 3, 0, TextureE.levels() - 1));

			Error += TextureF[0] == TextureD[1] ? 0 : 1;
			Error += TextureF[0] == TextureE[1] ? 0 : 1;
		}

		return Error;
	}

	int test_view3D
	(
		std::vector<gli::format> const & Formats, 
		gli::texture3d::extent_type const & TextureSize
	)
	{
		int Error(0);

		for(std::size_t i = 0; i < Formats.size(); ++i)
		{
			gli::texture3d TextureA(Formats[i], TextureSize, gli::levels(TextureSize));
			gli::texture3d TextureViewA(gli::view(
				TextureA, TextureA.base_level(), TextureA.max_level()));

			Error += TextureA == TextureViewA ? 0 : 1;

			gli::texture3d::extent_type SizeB(TextureSize / gli::texture3d::extent_type(2));
			gli::texture3d TextureB(Formats[i], SizeB, gli::levels(SizeB));

			gli::texture3d TextureViewB(gli::view(
				TextureA, TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureB == TextureViewB ? 0 : 1;

			gli::texture3d TextureViewD(gli::view(
				TextureA, TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureViewD == TextureViewB ? 0 : 1;

			gli::texture3d TextureD(gli::view(TextureA, 1, 3));

			Error += TextureA[1] == TextureD[0] ? 0 : 1;
			Error += TextureA[2] == TextureD[1] ? 0 : 1;

			gli::texture3d TextureE(gli::view(TextureD, 1, 1));

			Error += TextureE[0] == TextureD[1] ? 0 : 1;
			Error += TextureE[0] == TextureA[2] ? 0 : 1;
		}

		return Error;
	}

	int test_viewCube
	(
		std::vector<gli::format> const & Formats, 
		gli::texture_cube::extent_type const & TextureSize
	)
	{
		int Error(0);

		for(std::size_t i = 0; i < Formats.size(); ++i)
		{
			gli::texture_cube TextureA(Formats[i], TextureSize);

			gli::texture_cube TextureViewA(gli::view(
				TextureA,
				TextureA.base_face(), TextureA.max_face(),
				TextureA.base_level(), TextureA.max_level()));

			Error += TextureA == TextureViewA ? 0 : 1;

			gli::texture_cube::extent_type SizeB(TextureSize / gli::texture_cube::extent_type(2));
			gli::texture_cube TextureB(Formats[i], SizeB);

			gli::texture_cube TextureViewB(gli::view(
				TextureA,
				TextureA.base_face(), TextureA.max_face(),
				TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureB == TextureViewB ? 0 : 1;

			gli::texture_cube TextureViewD(gli::view(
				TextureA,
				TextureA.base_face(), TextureA.max_face(),
				TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureViewD == TextureViewB ? 0 : 1;

			gli::texture_cube TextureD(gli::view(
				TextureA, 0, TextureA.faces() -1, 1, 3));

			Error += TextureA[0][1] == TextureD[0][0] ? 0 : 1;
			Error += TextureA[0][2] == TextureD[0][1] ? 0 : 1;

			gli::texture_cube TextureE(gli::view(
				TextureD, 0, TextureD.faces() -1, 0, TextureD.levels() - 1));

			Error += TextureE == TextureD ? 0 : 1;
			Error += TextureE[0] == TextureD[0] ? 0 : 1;

			gli::texture_cube TextureF(gli::view(
				TextureE, 1, 3, 0, TextureE.levels() - 1));

			Error += TextureF[0] == TextureD[1] ? 0 : 1;
			Error += TextureF[0] == TextureE[1] ? 0 : 1;
		}

		return Error;
	}

	int test_viewCubeArray
	(
		std::vector<gli::format> const & Formats,
		gli::texture_cube_array::extent_type const & TextureSize
	)
	{
		int Error(0);

		for(std::size_t i = 0; i < Formats.size(); ++i)
		{
			gli::texture_cube_array TextureA(
				Formats[i],
				TextureSize,
				4);

			gli::texture_cube_array TextureViewA(gli::view(
				TextureA,
				TextureA.base_layer(), TextureA.max_layer(),
				TextureA.base_face(), TextureA.max_face(),
				TextureA.base_level(), TextureA.max_level()));

			Error += TextureA == TextureViewA ? 0 : 1;

			gli::texture_cube_array::extent_type SizeB(TextureSize / gli::texture_cube_array::extent_type(2));
			gli::texture_cube_array TextureB(
				Formats[i],
				SizeB,
				gli::texture_cube_array::size_type(4));

			gli::texture_cube_array TextureViewB(gli::view(
				TextureA,
				TextureA.base_layer(), TextureA.max_layer(),
				TextureA.base_face(), TextureA.max_face(),
				TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureB == TextureViewB ? 0 : 1;

			gli::texture_cube_array TextureViewD(gli::view(
				TextureA,
				TextureA.base_layer(), TextureA.max_layer(),
				TextureA.base_face(), TextureA.max_face(),
				TextureA.base_level() + 1, TextureA.max_level()));

			Error += TextureViewD == TextureViewB ? 0 : 1;

			gli::texture_cube_array TextureD(gli::view(
				TextureA,
				0, TextureA.layers() -1,
				0, TextureA.faces() -1,
				1, 3));

			Error += TextureA[0][0][1] == TextureD[0][0][0] ? 0 : 1;
			Error += TextureA[0][0][2] == TextureD[0][0][1] ? 0 : 1;

			gli::texture_cube_array TextureE(gli::view(
				TextureD,
				0, TextureA.layers() -1,
				0, TextureD.faces() -1,
				0, TextureD.levels() - 1));

			Error += TextureE == TextureD ? 0 : 1;
			Error += TextureE[0] == TextureD[0] ? 0 : 1;
			Error += TextureE[1] == TextureD[1] ? 0 : 1;

			gli::texture_cube_array TextureF(gli::view(
				TextureE,
				0, TextureA.layers() -1,
				1, 3,
				0, TextureE.levels() - 1));

			Error += TextureF[0][0] == TextureD[0][1] ? 0 : 1;
			Error += TextureF[1][0] == TextureD[1][1] ? 0 : 1;
			Error += TextureF[0][0] == TextureE[0][1] ? 0 : 1;
			Error += TextureF[1][0] == TextureE[1][1] ? 0 : 1;
		}

		return Error;
	}

	int run()
	{
		int Error(0);

		std::vector<gli::format> FormatsA;
		FormatsA.push_back(gli::FORMAT_RGBA8_UNORM_PACK8);
		FormatsA.push_back(gli::FORMAT_RGB8_UNORM_PACK8);
		FormatsA.push_back(gli::FORMAT_R8_SNORM_PACK8);
		FormatsA.push_back(gli::FORMAT_RGBA32_SFLOAT_PACK32);
		FormatsA.push_back(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8);
		FormatsA.push_back(gli::FORMAT_RGBA_BP_UNORM_BLOCK16);

		// 1D textures don't support compressed formats
		std::vector<gli::format> FormatsB;
		FormatsA.push_back(gli::FORMAT_RGBA8_UNORM_PACK8);
		FormatsA.push_back(gli::FORMAT_RGB8_UNORM_PACK8);
		FormatsA.push_back(gli::FORMAT_R8_SNORM_PACK8);
		FormatsA.push_back(gli::FORMAT_RGBA32_SFLOAT_PACK32);

		std::size_t const TextureSize(32);

		Error += test_view1D(FormatsB, gli::texture1d::extent_type(TextureSize));
		Error += test_view1DArray(FormatsB, gli::texture1d_array::extent_type(TextureSize));
		Error += test_view2D(FormatsA, gli::texture2d::extent_type(TextureSize));
		Error += test_view2DArray(FormatsA, gli::texture2d_array::extent_type(TextureSize));
		Error += test_view3D(FormatsA, gli::texture3d::extent_type(TextureSize));
		Error += test_viewCube(FormatsA, gli::texture_cube::extent_type(TextureSize));
		Error += test_viewCubeArray(FormatsA, gli::texture_cube::extent_type(TextureSize));

		return Error;
	}
}//namespace dim

namespace format
{
	int run()
	{
		int Error = 0;

		{
			gli::texture2d TextureA(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(1));
			gli::texture2d TextureB(gli::view(TextureA, gli::FORMAT_R32_UINT_PACK32));
			gli::texture2d TextureC(gli::view(TextureA));

			Error += TextureA.extent() == TextureB.extent() ? 0 : 1;
		}

		{
			gli::texture TextureA(gli::TARGET_2D, gli::FORMAT_RGB_DXT1_UNORM_BLOCK8, gli::texture::extent_type(4, 4, 1), 1, 1, 3);
			gli::texture TextureB(gli::view(TextureA, gli::FORMAT_RG32_UINT_PACK32));
			gli::texture TextureC(gli::TARGET_2D, gli::FORMAT_RG32_UINT_PACK32, gli::texture::extent_type(1), 1, 1, 3);

			gli::texture::extent_type const ExtentA0 = TextureA.extent(0);
			gli::texture::extent_type const ExtentB0 = TextureB.extent(0);
			gli::texture::extent_type const ExtentC0 = TextureC.extent(0);
			gli::texture::extent_type const ExtentA1 = TextureA.extent(1);
			gli::texture::extent_type const ExtentB1 = TextureB.extent(1);
			gli::texture::extent_type const ExtentC1 = TextureC.extent(1);
			gli::texture::extent_type const ExtentA2 = TextureA.extent(2);
			gli::texture::extent_type const ExtentB2 = TextureB.extent(2);
			gli::texture::extent_type const ExtentC2 = TextureC.extent(2);

			Error += ExtentA0 == gli::texture::extent_type(4, 4, 1) ? 0 : 1;
			Error += ExtentB0 == gli::texture::extent_type(1, 1, 1) ? 0 : 1;
			Error += ExtentC0 == gli::texture::extent_type(1, 1, 1) ? 0 : 1;
			Error += ExtentA1 == gli::texture::extent_type(2, 2, 1) ? 0 : 1;
			Error += ExtentB1 == gli::texture::extent_type(1, 1, 1) ? 0 : 1;
			Error += ExtentC1 == gli::texture::extent_type(1, 1, 1) ? 0 : 1;
			Error += ExtentA2 == gli::texture::extent_type(1, 1, 1) ? 0 : 1;
			Error += ExtentB2 == gli::texture::extent_type(1, 1, 1) ? 0 : 1;
			Error += ExtentC2 == gli::texture::extent_type(1, 1, 1) ? 0 : 1;

			gli::texture::size_type const SizeA = TextureA.size();
			gli::texture::size_type const SizeB = TextureB.size();
			gli::texture::size_type const SizeC = TextureC.size();

			Error += SizeA == gli::texture::size_type(gli::block_size(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8) * 3) ? 0 : 1;
			Error += SizeB == gli::texture::size_type(gli::block_size(gli::FORMAT_RG32_UINT_PACK32) * 3) ? 0 : 1;
			Error += SizeC == gli::texture::size_type(gli::block_size(gli::FORMAT_RG32_UINT_PACK32) * 3) ? 0 : 1;
		}

		{
			gli::texture2d TextureA(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8, gli::texture2d::extent_type(4));
			gli::texture2d TextureB(gli::view(TextureA, gli::FORMAT_RG32_UINT_PACK32));
			gli::texture2d TextureC(gli::FORMAT_RG32_UINT_PACK32, gli::texture2d::extent_type(1), 3);

			gli::texture2d::extent_type const ExtentA = TextureA.extent();
			gli::texture2d::extent_type const ExtentB = TextureB.extent();

			Error += TextureA.size() == TextureB.size() ? 0 : 1;
			Error += TextureA.size() == TextureC.size() ? 0 : 1;
			Error += TextureB == TextureC ? 0 : 1;
			Error += ExtentA == gli::texture2d::extent_type(4) ? 0 : 1;
			Error += ExtentB == gli::texture2d::extent_type(1) ? 0 : 1;
			Error += ExtentA != ExtentB ? 0 : 1;

			{
				gli::texture2d::extent_type const ExtentA0 = TextureA.extent(0);
				gli::texture2d::extent_type const ExtentB0 = TextureB.extent(0);
				gli::texture2d::extent_type const ExtentC0 = TextureC.extent(0);
				gli::texture2d::extent_type const ExtentA1 = TextureA.extent(1);
				gli::texture2d::extent_type const ExtentB1 = TextureB.extent(1);
				gli::texture2d::extent_type const ExtentC1 = TextureC.extent(1);
				gli::texture2d::extent_type const ExtentA2 = TextureA.extent(2);
				gli::texture2d::extent_type const ExtentB2 = TextureB.extent(2);
				gli::texture2d::extent_type const ExtentC2 = TextureC.extent(2);

				Error += ExtentA0 == gli::texture2d::extent_type(4, 4) ? 0 : 1;
				Error += ExtentB0 == gli::texture2d::extent_type(1, 1) ? 0 : 1;
				Error += ExtentC0 == gli::texture2d::extent_type(1, 1) ? 0 : 1;
				Error += ExtentA1 == gli::texture2d::extent_type(2, 2) ? 0 : 1;
				Error += ExtentB1 == gli::texture2d::extent_type(1, 1) ? 0 : 1;
				Error += ExtentC1 == gli::texture2d::extent_type(1, 1) ? 0 : 1;
				Error += ExtentA2 == gli::texture2d::extent_type(1, 1) ? 0 : 1;
				Error += ExtentB2 == gli::texture2d::extent_type(1, 1) ? 0 : 1;
				Error += ExtentC2 == gli::texture2d::extent_type(1, 1) ? 0 : 1;

				gli::texture2d::size_type const SizeA = TextureA.size();
				gli::texture2d::size_type const SizeB = TextureB.size();
				gli::texture2d::size_type const SizeC = TextureC.size();

				Error += SizeA == gli::texture::size_type(gli::block_size(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8) * 3) ? 0 : 1;
				Error += SizeB == gli::texture::size_type(gli::block_size(gli::FORMAT_RG32_UINT_PACK32) * 3) ? 0 : 1;
				Error += SizeC == gli::texture::size_type(gli::block_size(gli::FORMAT_RG32_UINT_PACK32) * 3) ? 0 : 1;
			}

			{
				gli::image const ImageA0 = TextureA[0];
				gli::image const ImageA1 = TextureA[1];
				gli::image const ImageA2 = TextureA[2];

				gli::image const ImageB0 = TextureB[0];
				gli::image const ImageB1 = TextureB[1];
				gli::image const ImageB2 = TextureB[2];

				gli::image const ImageC0 = TextureC[0];
				gli::image const ImageC1 = TextureC[1];
				gli::image const ImageC2 = TextureC[2];

				gli::image::extent_type const ExtentA0 = TextureA[0].extent();
				gli::image::extent_type const ExtentB0 = TextureB[0].extent();
				gli::image::extent_type const ExtentC0 = TextureC[0].extent();
				gli::image::extent_type const ExtentA1 = TextureA[1].extent();
				gli::image::extent_type const ExtentB1 = TextureB[1].extent();
				gli::image::extent_type const ExtentC1 = TextureC[1].extent();
				gli::image::extent_type const ExtentA2 = TextureA[2].extent();
				gli::image::extent_type const ExtentB2 = TextureB[2].extent();
				gli::image::extent_type const ExtentC2 = TextureC[2].extent();

				Error += ExtentA0 == gli::image::extent_type(4, 4, 1) ? 0 : 1;
				Error += ExtentB0 == gli::image::extent_type(1, 1, 1) ? 0 : 1;
				Error += ExtentC0 == gli::image::extent_type(1, 1, 1) ? 0 : 1;
				Error += ExtentA1 == gli::image::extent_type(2, 2, 1) ? 0 : 1;
				Error += ExtentB1 == gli::image::extent_type(1, 1, 1) ? 0 : 1;
				Error += ExtentC1 == gli::image::extent_type(1, 1, 1) ? 0 : 1;
				Error += ExtentA2 == gli::image::extent_type(1, 1, 1) ? 0 : 1;
				Error += ExtentB2 == gli::image::extent_type(1, 1, 1) ? 0 : 1;
				Error += ExtentC2 == gli::image::extent_type(1, 1, 1) ? 0 : 1;

				gli::image::size_type const SizeA0 = ImageA0.size();
				gli::image::size_type const SizeA1 = ImageA1.size();
				gli::image::size_type const SizeA2 = ImageA2.size();

				Error += SizeA0 == gli::image::size_type(gli::block_size(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8)) ? 0 : 1;
				Error += SizeA1 == gli::image::size_type(gli::block_size(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8)) ? 0 : 1;
				Error += SizeA2 == gli::image::size_type(gli::block_size(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8)) ? 0 : 1;

				gli::image::size_type const SizeB0 = ImageB0.size();
				gli::image::size_type const SizeB1 = ImageB1.size();
				gli::image::size_type const SizeB2 = ImageB2.size();

				Error += SizeB0 == gli::image::size_type(gli::block_size(gli::FORMAT_RG32_UINT_PACK32)) ? 0 : 1;
				Error += SizeB1 == gli::image::size_type(gli::block_size(gli::FORMAT_RG32_UINT_PACK32)) ? 0 : 1;
				Error += SizeB2 == gli::image::size_type(gli::block_size(gli::FORMAT_RG32_UINT_PACK32)) ? 0 : 1;

				gli::image::size_type const SizeC0 = ImageC0.size();
				gli::image::size_type const SizeC1 = ImageC1.size();
				gli::image::size_type const SizeC2 = ImageC2.size();

				Error += SizeC0 == gli::image::size_type(gli::block_size(gli::FORMAT_RG32_UINT_PACK32)) ? 0 : 1;
				Error += SizeC1 == gli::image::size_type(gli::block_size(gli::FORMAT_RG32_UINT_PACK32)) ? 0 : 1;
				Error += SizeC2 == gli::image::size_type(gli::block_size(gli::FORMAT_RG32_UINT_PACK32)) ? 0 : 1;
			}
		}

		{
			gli::texture2d TextureA(gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16, gli::texture2d::extent_type(4));
			gli::texture2d TextureB(gli::view(TextureA, gli::FORMAT_RGBA32_UINT_PACK32));
			gli::texture2d TextureC(gli::FORMAT_RGBA32_UINT_PACK32, gli::texture2d::extent_type(1), 3);
			gli::texture2d TextureD(gli::view(TextureC, gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16));

			Error += TextureA == TextureD ? 0 : 1;
			Error += TextureB == TextureC ? 0 : 1;

			Error += TextureA.extent() == gli::texture2d::extent_type(4) ? 0 : 1;
			Error += TextureB.extent() == gli::texture2d::extent_type(1) ? 0 : 1;
			Error += TextureA.extent() != TextureB.extent() ? 0 : 1;
		}

		{
			gli::texture2d TextureA(gli::FORMAT_RG32_UINT_PACK32, gli::texture2d::extent_type(4));
			gli::texture2d TextureB(gli::view(TextureA, gli::FORMAT_RG32_UINT_PACK32));
			gli::texture2d TextureC(gli::view(TextureA, gli::FORMAT_RGBA16_UINT_PACK16));

			Error += TextureA == TextureB ? 0 : 1;
			Error += !TextureC.empty() ? 0 : 1;
			Error += TextureC.size() == TextureA.size() ? 0 : 1;
			Error += TextureC.extent() == TextureA.extent() ? 0 : 1;
			Error += TextureC.base_level() == TextureA.base_level() ? 0 : 1;
			Error += TextureC.max_level() == TextureA.max_level() ? 0 : 1;
		}

		return Error;
	}
}//namespace format

namespace clear2d
{
	int run()
	{
		int Error = 0;

		glm::u8vec4 const Black(0, 0, 0, 255);
		glm::u8vec4 const Color(255, 127, 0, 255);

		gli::texture Texture(gli::TARGET_2D, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(8, 8, 1), 1, 1, 5);
		Texture.clear(Black);

		Texture.clear<glm::u8vec4>(0, 0, 1, glm::u8vec4(255, 127, 0, 255));

		gli::texture TextureView(gli::view(Texture, 0, 0, 0, 0, 1, 1));
		gli::texture TextureCopy(gli::duplicate(TextureView));
		Error += TextureView == TextureCopy ? 0 : 1;

		gli::texture TextureImage(gli::TARGET_2D, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(4, 4, 1), 1, 1, 1);
		TextureImage.clear(Color);

		Error += TextureView == TextureImage ? 0 : 1;
		Error += TextureView.size() == TextureImage.size() ? 0 : 1;
		Error += TextureView.size<glm::u8vec4>() == TextureImage.size<glm::u8vec4>() ? 0 : 1;

		return Error;
	}
}//namespace clear2d

namespace clear2d_array
{
	int run()
	{
		int Error = 0;

		glm::u8vec4 const Black(0, 0, 0, 255);
		glm::u8vec4 const Color(255, 127, 0, 255);

		gli::texture Texture(gli::TARGET_2D_ARRAY, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(8, 8, 1), 3, 1, 5);
		Texture.clear(Black);

		Texture.clear<glm::u8vec4>(1, 0, 1, glm::u8vec4(255, 127, 0, 255));

		gli::texture TextureView(gli::view(Texture, 1, 1, 0, 0, 1, 1));
		gli::texture TextureCopy(gli::duplicate(TextureView));
		Error += TextureView == TextureCopy ? 0 : 1;

		gli::texture TextureImage(gli::TARGET_2D_ARRAY, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(4, 4, 1), 1, 1, 1);
		TextureImage.clear(Color);

		Error += TextureView == TextureImage ? 0 : 1;
		Error += TextureView.size() == TextureImage.size() ? 0 : 1;
		Error += TextureView.size<glm::u8vec4>() == TextureImage.size<glm::u8vec4>() ? 0 : 1;

		return Error;
	}
}//namespace clear2d_array

namespace clear_cube
{
	int run()
	{
		int Error = 0;

		glm::u8vec4 const Black(0, 0, 0, 255);
		glm::u8vec4 const Color(255, 127, 0, 255);

		gli::texture Texture(gli::TARGET_CUBE, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(8, 8, 1), 1, 6, 5);
		Texture.clear(Black);

		for(gli::texture::size_type FaceIndex = 0; FaceIndex < 6; ++FaceIndex)
			Texture.clear<glm::u8vec4>(0, FaceIndex, 1, glm::u8vec4(255, 127, 0, 255));

		gli::texture TextureView(gli::view(Texture, 0, 0, 0, 5, 1, 1));
		gli::texture TextureCopy(gli::duplicate(TextureView));
		Error += TextureView == TextureCopy ? 0 : 1;

		gli::texture TextureImage(gli::TARGET_CUBE, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(4, 4, 1), 1, 6, 1);
		TextureImage.clear(Color);

		Error += TextureView == TextureImage ? 0 : 1;
		Error += TextureView.size() == TextureImage.size() ? 0 : 1;
		Error += TextureView.size<glm::u8vec4>() == TextureImage.size<glm::u8vec4>() ? 0 : 1;

		return Error;
	}
}//namespace clear_cube

namespace clear_cube_array
{
	int run()
	{
		int Error = 0;

		glm::u8vec4 const Black(0, 0, 0, 255);
		glm::u8vec4 const Color(255, 127, 0, 255);

		gli::texture Texture(gli::TARGET_CUBE_ARRAY, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(8, 8, 1), 3, 6, 5);
		Texture.clear(Black);

		for(gli::texture::size_type FaceIndex = 0; FaceIndex < 6; ++FaceIndex)
			Texture.clear<glm::u8vec4>(1, FaceIndex, 1, glm::u8vec4(255, 127, 0, 255));

		gli::texture TextureView(gli::view(Texture, 1, 1, 0, 5, 1, 1));
		gli::texture TextureCopy(gli::duplicate(TextureView));
		Error += TextureView == TextureCopy ? 0 : 1;

		gli::texture TextureImage(gli::TARGET_CUBE_ARRAY, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(4, 4, 1), 1, 6, 1);
		TextureImage.clear(Color);

		Error += TextureView == TextureImage ? 0 : 1;
		Error += TextureView.size() == TextureImage.size() ? 0 : 1;
		Error += TextureView.size<glm::u8vec4>() == TextureImage.size<glm::u8vec4>() ? 0 : 1;

		return Error;
	}
}//namespace clear_cube_array

namespace size
{
	int run()
	{
		int Error = 0;

		gli::texture Texture(gli::TARGET_2D, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(8, 8, 1), 1, 1, 5);

		gli::texture TextureView(gli::view(Texture, 0, 0, 0, 0, 1, 1));

		gli::texture TextureImage(gli::TARGET_2D, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(4, 4, 1), 1, 1, 1);

		Error += TextureView.size() == TextureImage.size() ? 0 : 1;

		return Error;
	}
}//namespace size

namespace layers
{
	// Normalize the extent of any texture type to a three dimensional extent so that
	// typed views can be compared against the generic source texture.
	inline gli::texture::extent_type to_extent3(gli::texture::extent_type const & Extent)
	{
		return Extent;
	}

	inline gli::texture::extent_type to_extent3(gli::extent2d const & Extent)
	{
		return gli::texture::extent_type(Extent, 1);
	}

	inline gli::texture::extent_type to_extent3(gli::extent1d const & Extent)
	{
		return gli::texture::extent_type(Extent.x, 1, 1);
	}

	// A view isolating layers, faces and levels must keep, for each image, the offset,
	// the extent and the level size of the source storage it references.
	template <typename texType>
	int check(gli::texture const & Src, texType const & View,
		gli::texture::size_type BaseLayer, gli::texture::size_type MaxLayer,
		gli::texture::size_type BaseFace, gli::texture::size_type MaxFace,
		gli::texture::size_type BaseLevel, gli::texture::size_type MaxLevel)
	{
		int Error(0);

		Error += View.layers() == MaxLayer - BaseLayer + 1 ? 0 : 1;
		Error += View.faces() == MaxFace - BaseFace + 1 ? 0 : 1;
		Error += View.levels() == MaxLevel - BaseLevel + 1 ? 0 : 1;
		Error += View.base_layer() == Src.base_layer() + BaseLayer ? 0 : 1;
		Error += View.base_face() == Src.base_face() + BaseFace ? 0 : 1;
		Error += View.base_level() == Src.base_level() + BaseLevel ? 0 : 1;

		for(gli::texture::size_type Layer = 0; Layer < View.layers(); ++Layer)
		for(gli::texture::size_type Face = 0; Face < View.faces(); ++Face)
		for(gli::texture::size_type Level = 0; Level < View.levels(); ++Level)
		{
			Error += View.data(Layer, Face, Level) == Src.data(BaseLayer + Layer, BaseFace + Face, BaseLevel + Level) ? 0 : 1;
			Error += View.size(Level) == Src.size(BaseLevel + Level) ? 0 : 1;
			Error += to_extent3(View.extent(Level)) == Src.extent(BaseLevel + Level) ? 0 : 1;
		}

		return Error;
	}

	int run()
	{
		int Error = 0;

		// Non square, odd dimensions and multiple layers with a partial mipmap chain
		{
			gli::texture Src(gli::TARGET_2D_ARRAY, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(7, 5, 1), 3, 1, 4);
			gli::texture View(gli::view(Src, 1, 2, 0, 0, 1, 2));

			Error += check(Src, View, 1, 2, 0, 0, 1, 2);

			Error += View.size() == 2 * (Src.size(1) + Src.size(2)) ? 0 : 1;
			Error += View.extent(0) == gli::texture::extent_type(3, 2, 1) ? 0 : 1;
			Error += View.extent(1) == gli::texture::extent_type(1, 1, 1) ? 0 : 1;
		}

		// 1d array view with an odd extent
		{
			gli::texture Src(gli::TARGET_1D_ARRAY, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(9, 1, 1), 4, 1, 3);
			gli::texture View(gli::view(Src, 2, 3, 0, 0, 1, 2));

			Error += check(Src, View, 2, 3, 0, 0, 1, 2);
		}

		// 3d view with non square, odd dimensions
		{
			gli::texture Src(gli::TARGET_3D, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(9, 5, 3), 1, 1, 3);
			gli::texture View(gli::view(Src, 0, 0, 0, 0, 1, 2));

			Error += check(Src, View, 0, 0, 0, 0, 1, 2);
		}

		// Cube view selecting a subset of faces: the face offset must be preserved.
		// The typed overload must be used so that the specialized view function is
		// exercised, not only the generic texture one.
		{
			gli::texture_cube Src(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture_cube::extent_type(6), 3);
			gli::texture_cube View(gli::view(Src, 2, 4, 1, 2));

			Error += check(Src, View, 0, 0, 2, 4, 1, 2);

			Error += View.faces() == 3 ? 0 : 1;
			Error += View.base_face() == 2 ? 0 : 1;
			Error += View.max_face() == 4 ? 0 : 1;

			for(gli::texture::size_type Face = 0; Face < View.faces(); ++Face)
			for(gli::texture::size_type Level = 0; Level < View.levels(); ++Level)
				Error += View.data(0, Face, Level) == Src.data(0, 2 + Face, 1 + Level) ? 0 : 1;
		}

		// Cube array view selecting layers and faces
		{
			gli::texture_cube_array Src(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture_cube_array::extent_type(3), 3, 2);
			gli::texture_cube_array View(gli::view(Src, 1, 2, 1, 3, 1, 1));

			Error += check(Src, View, 1, 2, 1, 3, 1, 1);

			Error += View.layers() == 2 && View.faces() == 3 && View.levels() == 1 ? 0 : 1;

			for(gli::texture::size_type Layer = 0; Layer < View.layers(); ++Layer)
			for(gli::texture::size_type Face = 0; Face < View.faces(); ++Face)
				Error += View.data(Layer, Face, 0) == Src.data(1 + Layer, 1 + Face, 1) ? 0 : 1;
		}

		// A view of a view must compose the offsets without losing them
		{
			gli::texture_cube Src(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture_cube::extent_type(4), 3);
			gli::texture_cube Inner(gli::view(Src, 1, 4, 0, 2));
			gli::texture_cube Outer(gli::view(Inner, 2, 3, 1, 2));

			Error += Outer.base_face() == 3 && Outer.max_face() == 4 ? 0 : 1;
			Error += Outer.base_level() == 1 && Outer.max_level() == 2 ? 0 : 1;

			for(gli::texture::size_type Face = 0; Face < Outer.faces(); ++Face)
			for(gli::texture::size_type Level = 0; Level < Outer.levels(); ++Level)
				Error += Outer.data(0, Face, Level) == Src.data(0, 3 + Face, 1 + Level) ? 0 : 1;
		}

		return Error;
	}
}//namespace layers

namespace crossing
{
	// Writing an image through a view must not leak into the images adjacent to the
	// view in the storage.
	int run()
	{
		int Error = 0;

		glm::u8vec4 const Black(0, 0, 0, 0);
		glm::u8vec4 const Color(1, 2, 3, 4);

		gli::texture Texture(gli::TARGET_2D_ARRAY, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(8, 8, 1), 3, 1, 4);
		Texture.clear(Black);

		gli::texture View(gli::view(Texture, 1, 1, 0, 0, 2, 3));
		View.clear(Color);

		for(gli::texture::size_type Layer = 0; Layer < Texture.layers(); ++Layer)
		for(gli::texture::size_type Level = 0; Level < Texture.levels(); ++Level)
		{
			glm::u8vec4 const* Data = Texture.data<glm::u8vec4>(Layer, 0, Level);
			bool const InView = Layer == 1 && (Level == 2 || Level == 3);

			bool IsColor = true;
			for(gli::texture::size_type Texel = 0, TexelCount = Texture.size(Level) / sizeof(glm::u8vec4); Texel < TexelCount; ++Texel)
				IsColor = IsColor && Data[Texel] == Color;

			Error += InView == IsColor ? 0 : 1;
		}

		return Error;
	}
}//namespace crossing

namespace reinterpret
{
	// Reinterpreting a compressed, padded storage with a compatible format must keep
	// the per level offsets and sizes of the source. The extent of the view is
	// expressed in the block grid of the view format so that the stride of each level
	// remains consistent with the storage it references.
	int run()
	{
		int Error = 0;

		gli::texture Src(gli::TARGET_2D_ARRAY, gli::FORMAT_RGB_DXT1_UNORM_BLOCK8, gli::texture::extent_type(9, 5, 1), 3, 1, 3);
		gli::texture View(gli::view(Src, gli::FORMAT_RG32_UINT_PACK32));

		Error += View.size() == Src.size() ? 0 : 1;

		for(gli::texture::size_type Layer = 0; Layer < View.layers(); ++Layer)
		for(gli::texture::size_type Level = 0; Level < View.levels(); ++Level)
		{
			Error += View.data(Layer, 0, Level) == Src.data(Layer, 0, Level) ? 0 : 1;
			Error += View.size(Level) == Src.size(Level) ? 0 : 1;
		}

		// The block count of a level is the same in the source and the view, the view
		// extent must therefore be the block count expanded by the view block extent.
		glm::ivec3 const ViewBlockExtent = gli::block_extent(gli::FORMAT_RG32_UINT_PACK32);
		glm::ivec3 const SourceBlockExtent = gli::block_extent(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8);

		for(gli::texture::size_type Level = 0; Level < View.levels(); ++Level)
		{
			glm::ivec3 const BlockCount = glm::ceilMultiple(Src.extent(Level), SourceBlockExtent) / SourceBlockExtent;
			Error += View.extent(Level) == gli::texture::extent_type(BlockCount * ViewBlockExtent) ? 0 : 1;
		}

		// The view block grid of the odd level is 3x2 blocks, not the 2x1 texels that
		// a naive texel division would produce.
		Error += View.extent(0) == gli::texture::extent_type(3, 2, 1) ? 0 : 1;
		Error += View.extent(1) == gli::texture::extent_type(1, 1, 1) ? 0 : 1;

		return Error;
	}
}//namespace reinterpret

namespace addressing
{
	// load and store of a view must use the level stride of the storage: a view of a
	// subset of levels must read and write the image it references and nothing else.
	int run()
	{
		int Error = 0;

		gli::texture Texture(gli::TARGET_2D_ARRAY, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(6, 4, 1), 2, 1, 4);

		glm::u8vec4 const Value(11, 22, 33, 44);

		for(gli::texture::size_type Layer = 0; Layer < Texture.layers(); ++Layer)
		for(gli::texture::size_type Level = 0; Level < Texture.levels(); ++Level)
			Texture.clear<glm::u8vec4>(Layer, 0, Level, glm::u8vec4(0));

		gli::texture View(gli::view(Texture, 1, 1, 0, 0, 1, 2));

		for(gli::texture::size_type Layer = 0; Layer < View.layers(); ++Layer)
		for(gli::texture::size_type Level = 0; Level < View.levels(); ++Level)
		{
			gli::texture::extent_type const Extent = View.extent(Level);
			for(int y = 0; y < Extent.y; ++y)
			for(int x = 0; x < Extent.x; ++x)
				View.store<glm::u8vec4>(gli::texture::extent_type(x, y, 0), Layer, 0, Level, Value);
		}

		for(gli::texture::size_type Layer = 0; Layer < Texture.layers(); ++Layer)
		for(gli::texture::size_type Level = 0; Level < Texture.levels(); ++Level)
		{
			bool const InView = Layer == 1 && (Level == 1 || Level == 2);

			gli::u8vec4 const* Data = Texture.data<glm::u8vec4>(Layer, 0, Level);
			for(gli::texture::size_type Texel = 0, TexelCount = Texture.size(Level) / sizeof(glm::u8vec4); Texel < TexelCount; ++Texel)
				Error += (Data[Texel] == Value) == InView ? 0 : 1;
		}

		// The values read back through the view are the values written through it.
		for(gli::texture::size_type Layer = 0; Layer < View.layers(); ++Layer)
		for(gli::texture::size_type Level = 0; Level < View.levels(); ++Level)
		{
			gli::texture::extent_type const Extent = View.extent(Level);
			for(int y = 0; y < Extent.y; ++y)
			for(int x = 0; x < Extent.x; ++x)
				Error += View.load<glm::u8vec4>(gli::texture::extent_type(x, y, 0), Layer, 0, Level) == Value ? 0 : 1;
		}

		// The same invariant must hold for the sampler clear path which writes a view
		// through the convert interface. The view keeps all the layers but only the two
		// first levels out of four, so the images it references are not contiguous with
		// the remaining levels of each layer.
		{
			for(gli::texture::size_type Layer = 0; Layer < Texture.layers(); ++Layer)
			for(gli::texture::size_type Level = 0; Level < Texture.levels(); ++Level)
				Texture.clear<glm::u8vec4>(Layer, 0, Level, glm::u8vec4(0));

			gli::texture ViewSampler(gli::view(Texture, 0, Texture.layers() - 1, 0, 0, 0, 1));
			gli::fsampler2DArray Sampler(gli::texture2d_array(ViewSampler), gli::WRAP_CLAMP_TO_EDGE, gli::FILTER_NEAREST, gli::FILTER_NEAREST);
			Sampler.clear(glm::vec4(1.0f));

			for(gli::texture::size_type Layer = 0; Layer < Texture.layers(); ++Layer)
			for(gli::texture::size_type Level = 0; Level < Texture.levels(); ++Level)
			{
				bool const InView = Level == 0 || Level == 1;

				glm::u8vec4 const* Data = Texture.data<glm::u8vec4>(Layer, 0, Level);
				for(gli::texture::size_type Texel = 0, TexelCount = Texture.size(Level) / sizeof(glm::u8vec4); Texel < TexelCount; ++Texel)
					Error += (Data[Texel] == glm::u8vec4(255)) == InView ? 0 : 1;
			}
		}

		return Error;
	}
}//namespace addressing

int main()
{
	int Error = 0;

	Error += dim::run();
	Error += format::run();
	Error += clear2d::run();
	Error += clear2d_array::run();
	Error += clear_cube::run();
	Error += clear_cube_array::run();
	Error += size::run();
	Error += layers::run();
	Error += crossing::run();
	Error += reinterpret::run();
	Error += addressing::run();

	return Error;
}
