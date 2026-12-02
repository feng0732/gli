/// @file core_sparse_mipmap.cpp
/// Behavior coverage for sparse mipmap layers and their level iterators.
///
/// The tests exercise the valid range of sparse level layouts:
///  - sparse sets with missing intermediate levels,
///  - single-level textures and empty ranges,
///  - 2D arrays, cube maps and cube arrays,
///  - forward and reverse traversal,
///  - begin/end identities and boundary positions,
///  - real level numbers, per-level view dimensions and byte sizes,
///  - storage aliasing / addressing through one-level views,
///  - iterator invalidation boundaries after structural and data modification.

#include <gli/sparse_mipmap.hpp>
#include <gli/texture2d.hpp>
#include <gli/texture_cube.hpp>
#include <gli/texture2d_array.hpp>
#include <gli/texture_cube_array.hpp>
#include <gli/view.hpp>

#include <cstdio>
#include <cstddef>
#include <vector>
#include <algorithm>
#include <iterator>

namespace
{
	typedef gli::texture::size_type size_type;

	// Variadic so commas inside braced initializers or nested calls in the
	// condition are forwarded verbatim instead of splitting macro arguments.
	#define SMT_CHECK(Error, ...) \
		do { \
			if(!(__VA_ARGS__)) \
			{ \
				++(Error); \
				std::fprintf(stderr, \
					"[core_sparse_mipmap] CHECK failed %s:%d: %s\n", \
					__FILE__, __LINE__, #__VA_ARGS__); \
			} \
		} while(0)

	// Component-wise extent comparison that accepts both extent2d and extent3d
	// values (the z component of every 2D/cube level layout is always 1).
	template <typename VecA, typename VecB>
	bool extent_xy_equal(VecA const& A, VecB const& B)
	{
		return A.x == B.x && A.y == B.y;
	}

	bool extent3_equal(gli::texture::extent_type const& A, gli::texture::extent_type const& B)
	{
		return A.x == B.x && A.y == B.y && A.z == B.z;
	}

	glm::u8vec4 marker(unsigned int A, unsigned int B, unsigned int C = 0xAB, unsigned int D = 0xFF)
	{
		return glm::u8vec4(
			static_cast<glm::uint8>(A),
			static_cast<glm::uint8>(B),
			static_cast<glm::uint8>(C),
			static_cast<glm::uint8>(D));
	}

	bool marker_equal(glm::u8vec4 const& A, glm::u8vec4 const& B)
	{
		return glm::all(glm::equal(A, B));
	}

	int chain_side(size_type BaseSide, size_type Level)
	{
		return static_cast<int>(std::max<size_type>(1, BaseSide >> Level));
	}

	std::vector<size_type> forward_levels(gli::sparse_mipmap_range const& Range)
	{
		std::vector<size_type> Result;
		for(gli::sparse_mipmap_range::const_iterator It = Range.cbegin(); It != Range.cend(); ++It)
			Result.push_back(It.level());
		return Result;
	}

	std::vector<int> forward_widths(gli::sparse_mipmap_range const& Range)
	{
		std::vector<int> Result;
		for(gli::sparse_mipmap_range::const_iterator It = Range.cbegin(); It != Range.cend(); ++It)
			Result.push_back((*It).extent().x);
		return Result;
	}

	std::vector<size_type> reverse_levels(gli::sparse_mipmap_range const& Range)
	{
		std::vector<size_type> Result;
		for(gli::sparse_mipmap_range::const_reverse_iterator It = Range.crbegin(); It != Range.crend(); ++It)
			Result.push_back((*It).level());
		return Result;
	}

	std::vector<int> reverse_widths(gli::sparse_mipmap_range const& Range)
	{
		std::vector<int> Result;
		for(gli::sparse_mipmap_range::const_reverse_iterator It = Range.crbegin(); It != Range.crend(); ++It)
			Result.push_back((*It).extent().x);
		return Result;
	}
}//namespace

// Dense chain: every level exists and the iterator range covers exactly [0, Levels).
int test_dense_chain_begin_end()
{
	int Error = 0;

	gli::texture2d Tex(gli::FORMAT_RGBA8_UNORM_PACK8, gli::extent2d(64, 64), 7);
	SMT_CHECK(Error, !Tex.empty());
	SMT_CHECK(Error, Tex.levels() == 7);

	gli::sparse_mipmap_range Range(Tex);
	const std::vector<size_type> ExpectedLevels = {0, 1, 2, 3, 4, 5, 6};

	SMT_CHECK(Error, !Range.empty());
	SMT_CHECK(Error, Range.size() == 7);
	SMT_CHECK(Error, Range.texture_levels() == 7);
	SMT_CHECK(Error, Range.version() == 0);
	SMT_CHECK(Error, Range.levels() == ExpectedLevels);

	// begin/end are stable identity boundaries and delimit the whole chain.
	SMT_CHECK(Error, Range.begin() == Range.begin());
	SMT_CHECK(Error, Range.end() == Range.end());
	SMT_CHECK(Error, Range.begin() != Range.end());
	SMT_CHECK(Error, std::distance(Range.begin(), Range.end()) == static_cast<std::ptrdiff_t>(7));

	// Explicit forward iterator: position, real level number, dimensions and bytes.
	size_type Index = 0;
	for(gli::sparse_mipmap_range::iterator It = Range.begin(); It != Range.end(); ++It, ++Index)
	{
		SMT_CHECK(Error, It.position() == Index);
		SMT_CHECK(Error, It.level() == Index);

		gli::sparse_mipmap_level Level = *It;
		SMT_CHECK(Error, Level.valid());
		SMT_CHECK(Error, Level.level() == Index);

		int const Side = chain_side(64, Index);
		SMT_CHECK(Error, Level.extent().x == Side);
		SMT_CHECK(Error, Level.extent().y == Side);
		SMT_CHECK(Error, Level.extent().z == 1);
		SMT_CHECK(Error, extent_xy_equal(Level.extent(), Tex.extent(Index)));
		SMT_CHECK(Error, Level.size() == Tex.size(Index));
		SMT_CHECK(Error, Level.size() == static_cast<size_type>(Side) * Side * 4);
		SMT_CHECK(Error, It->level() == Index);
		SMT_CHECK(Error, It->extent().x == Side);
	}
	SMT_CHECK(Error, Index == 7);

	// Advancing to the end reaches the exact sentinel and never dereferences it.
	gli::sparse_mipmap_range::iterator EndIt = Range.begin();
	while(EndIt != Range.end())
		++EndIt;
	SMT_CHECK(Error, EndIt == Range.end());
	SMT_CHECK(Error, EndIt.position() == 7);

	// Const iteration and mutable->const iterator conversion.
	gli::sparse_mipmap_range const& ConstRange = Range;
	SMT_CHECK(Error, forward_levels(ConstRange) == ExpectedLevels);
	SMT_CHECK(Error, std::distance(ConstRange.cbegin(), ConstRange.cend()) == static_cast<std::ptrdiff_t>(7));

	gli::sparse_mipmap_range::const_iterator Converted = Range.begin();
	SMT_CHECK(Error, Converted == Range.cbegin());
	SMT_CHECK(Error, Converted.level() == 0);
	SMT_CHECK(Error, Converted.valid());

	// Range-for value semantics yields the same ordered level numbers.
	std::vector<size_type> ForLevels;
	for(gli::sparse_mipmap_level Level : Range)
		ForLevels.push_back(Level.level());
	SMT_CHECK(Error, ForLevels == ExpectedLevels);

	// Free helper produces an equivalent dense range.
	gli::sparse_mipmap_range HelperRange = gli::sparse_mipmaps(Tex);
	SMT_CHECK(Error, HelperRange.levels() == ExpectedLevels);

	return Error;
}

// Sparse layout with missing intermediate levels: numbers are preserved and the
// iterator skips gaps while dimensions stay aligned with the real chain.
int test_sparse_missing_intermediate_levels()
{
	int Error = 0;

	gli::texture2d Tex(gli::FORMAT_RGBA8_UNORM_PACK8, gli::extent2d(64, 64), 7);
	const std::vector<size_type> SparseLevels = {0, 2, 5, 6};
	const std::vector<size_type> ExpectedForward = {0, 2, 5, 6};
	const std::vector<int> ExpectedWidths = {64, 16, 2, 1};
	const std::vector<size_type> ExpectedReverse = {6, 5, 2, 0};
	const std::vector<int> ExpectedReverseWidths = {1, 2, 16, 64};

	gli::sparse_mipmap_range Range(Tex, SparseLevels);

	// Unsorted input with duplicates is normalized to the same unique layout.
	gli::sparse_mipmap_range Normalized(Tex, {6, 0, 2, 2, 5, 0});
	SMT_CHECK(Error, Range.levels() == ExpectedForward);
	SMT_CHECK(Error, Normalized.levels() == ExpectedForward);
	SMT_CHECK(Error, Range.size() == 4);
	// The underlying texture still owns the complete 7-level chain.
	SMT_CHECK(Error, Range.texture_levels() == 7);

	SMT_CHECK(Error, forward_levels(Range) == ExpectedForward);
	SMT_CHECK(Error, forward_widths(Range) == ExpectedWidths);
	SMT_CHECK(Error, reverse_levels(Range) == ExpectedReverse);
	SMT_CHECK(Error, reverse_widths(Range) == ExpectedReverseWidths);

	// Every visited entry must resolve to the genuine level and alias storage.
	for(gli::sparse_mipmap_range::iterator It = Range.begin(); It != Range.end(); ++It)
	{
		size_type const LevelNumber = It.level();
		int const Side = chain_side(64, LevelNumber);

		gli::sparse_mipmap_level Entry = *It;
		SMT_CHECK(Error, Entry.valid());
		SMT_CHECK(Error, Entry.level() == LevelNumber);
		SMT_CHECK(Error, Entry.extent().x == Side);
		SMT_CHECK(Error, Entry.extent().y == Side);
		SMT_CHECK(Error, extent_xy_equal(Entry.extent(), Tex.extent(LevelNumber)));
		SMT_CHECK(Error, Entry.size() == Tex.size(LevelNumber));
		SMT_CHECK(Error, Entry.size() == static_cast<size_type>(Side) * Side * 4);

		gli::texture OneLevel = Entry.level_view();
		SMT_CHECK(Error, OneLevel.levels() == 1);
		SMT_CHECK(Error, OneLevel.layers() == 1);
		SMT_CHECK(Error, OneLevel.faces() == 1);
		SMT_CHECK(Error, OneLevel.base_level() == Tex.base_level() + LevelNumber);
		SMT_CHECK(Error, extent_xy_equal(OneLevel.extent(0), Tex.extent(LevelNumber)));
		// The one-level view starts at exactly the parent level image address.
		SMT_CHECK(Error, OneLevel.data(0, 0, 0) == Tex.data(0, 0, LevelNumber));

		// Write through the iterated one-level view and read the same storage via
		// the original chain at the sparse level number (catches offset/numbering
		// mistakes, not just iteration counts).
		glm::u8vec4 const Marker = marker(10 + LevelNumber, 11, 12, 255);
		gli::texture2d OneLevel2d(OneLevel);
		OneLevel2d.store<glm::u8vec4>(gli::extent2d(0, 0), 0, Marker);

		glm::u8vec4 ReadFromChain = Tex.load<glm::u8vec4>(gli::extent2d(0, 0), LevelNumber);
		SMT_CHECK(Error, marker_equal(ReadFromChain, Marker));

		glm::u8vec4 ReadFromView = OneLevel2d.load<glm::u8vec4>(gli::extent2d(0, 0), 0);
		SMT_CHECK(Error, marker_equal(ReadFromView, Marker));
	}

	// Reverse iterator adaptor boundaries correspond to the forward sentinels.
	SMT_CHECK(Error, Range.rbegin().base() == Range.end());
	SMT_CHECK(Error, Range.rend().base() == Range.begin());
	SMT_CHECK(Error, Range.crbegin().base() == Range.cend());
	SMT_CHECK(Error, Range.crend().base() == Range.cbegin());

	// Explicit std::reverse_iterator traversal with pre/post increment and
	// decrement semantics.
	{
		std::vector<size_type> ManualReverse;
		gli::sparse_mipmap_range::reverse_iterator RIt = Range.rbegin();
		gli::sparse_mipmap_range::reverse_iterator REnd = Range.rend();
		SMT_CHECK(Error, RIt != REnd);

		// Clean full reverse walk using pre-increment.
		while(RIt != REnd)
		{
			ManualReverse.push_back((*RIt).level());
			++RIt;
		}
		SMT_CHECK(Error, RIt == REnd);
		SMT_CHECK(Error, ManualReverse == ExpectedReverse);

		// Post-increment returns the previous reverse position (larger level).
		gli::sparse_mipmap_range::reverse_iterator PostIt = Range.rbegin();
		gli::sparse_mipmap_range::reverse_iterator PostOld = PostIt++;
		SMT_CHECK(Error, (*PostOld).level() == 6);
		SMT_CHECK(Error, (*PostIt).level() == 5);

		// Decrement of a reverse iterator walks back toward the larger level.
		--PostIt;
		SMT_CHECK(Error, (*PostIt).level() == 6);

		// The adapted reverse range has the exact forward sentinels as bases.
		SMT_CHECK(Error, Range.rbegin().base() == Range.end());
		SMT_CHECK(Error, Range.rend().base() == Range.begin());
	}

	// Random-access indexing over the sparse list uses list positions while the
	// handles report the real (gapped) level numbers.
	SMT_CHECK(Error, Range.begin()[0].level() == 0);
	SMT_CHECK(Error, Range.begin()[1].level() == 2);
	SMT_CHECK(Error, Range.begin()[2].level() == 5);
	SMT_CHECK(Error, Range.begin()[3].level() == 6);
	SMT_CHECK(Error, Range.begin() + 4 == Range.end());
	SMT_CHECK(Error, Range.end() - 4 == Range.begin());
	SMT_CHECK(Error, Range.end() - Range.begin() == static_cast<std::ptrdiff_t>(4));
	SMT_CHECK(Error, Range.begin() - Range.end() == static_cast<std::ptrdiff_t>(-4));

	return Error;
}

// Single-level textures and empty ranges have explicit begin==end semantics.
int test_single_level_and_empty_ranges()
{
	int Error = 0;

	gli::texture2d Tex(gli::FORMAT_RGBA8_UNORM_PACK8, gli::extent2d(16, 16), 1);
	SMT_CHECK(Error, Tex.levels() == 1);

	gli::sparse_mipmap_range Dense(Tex);
	const std::vector<size_type> OnlyZero = {0};
	SMT_CHECK(Error, Dense.size() == 1);
	SMT_CHECK(Error, Dense.levels() == OnlyZero);
	SMT_CHECK(Error, Dense.begin() != Dense.end());
	SMT_CHECK(Error, std::distance(Dense.begin(), Dense.end()) == static_cast<std::ptrdiff_t>(1));

	gli::sparse_mipmap_range::iterator It = Dense.begin();
	SMT_CHECK(Error, It.level() == 0);
	SMT_CHECK(Error, (*It).extent().x == 16);
	SMT_CHECK(Error, (*It).extent().y == 16);
	SMT_CHECK(Error, (*It).size() == static_cast<size_type>(16 * 16 * 4));
	++It;
	SMT_CHECK(Error, It == Dense.end());

	const std::vector<size_type> ReverseOne = reverse_levels(Dense);
	SMT_CHECK(Error, ReverseOne == OnlyZero);
	SMT_CHECK(Error, Dense.rbegin().base() == Dense.end());
	SMT_CHECK(Error, Dense.rend().base() == Dense.begin());

	// The sole level can also be named explicitly in a sparse set.
	gli::sparse_mipmap_range ExplicitOne(Tex, {0});
	SMT_CHECK(Error, ExplicitOne.size() == 1);
	SMT_CHECK(Error, (*ExplicitOne.begin()).level() == 0);
	SMT_CHECK(Error, (*ExplicitOne.rbegin()).level() == 0);

	// An empty sparse set over a valid one-level texture is a real empty range.
	gli::sparse_mipmap_range EmptySet(Tex, {});
	SMT_CHECK(Error, EmptySet.empty());
	SMT_CHECK(Error, EmptySet.size() == 0);
	SMT_CHECK(Error, EmptySet.begin() == EmptySet.end());
	SMT_CHECK(Error, EmptySet.cbegin() == EmptySet.cend());
	SMT_CHECK(Error, EmptySet.rbegin() == EmptySet.rend());
	SMT_CHECK(Error, EmptySet.crbegin() == EmptySet.crend());
	SMT_CHECK(Error, std::distance(EmptySet.begin(), EmptySet.end()) == 0);
	SMT_CHECK(Error, forward_levels(EmptySet).empty());
	SMT_CHECK(Error, reverse_levels(EmptySet).empty());
	{
		int VisitCount = 0;
		for(gli::sparse_mipmap_level Level : EmptySet)
		{
			(void)Level;
			++VisitCount;
		}
		SMT_CHECK(Error, VisitCount == 0);
	}

	// A default-constructed empty texture and a default range are empty too.
	gli::texture EmptyTexture;
	SMT_CHECK(Error, EmptyTexture.empty());
	gli::sparse_mipmap_range EmptyFromTexture(EmptyTexture);
	SMT_CHECK(Error, EmptyFromTexture.empty());
	SMT_CHECK(Error, EmptyFromTexture.begin() == EmptyFromTexture.end());
	SMT_CHECK(Error, EmptyFromTexture.rbegin() == EmptyFromTexture.rend());

	gli::sparse_mipmap_range DefaultRange;
	SMT_CHECK(Error, DefaultRange.empty());
	SMT_CHECK(Error, DefaultRange.size() == 0);
	SMT_CHECK(Error, DefaultRange.begin() == DefaultRange.end());
	SMT_CHECK(Error, DefaultRange.cbegin() == DefaultRange.cend());
	SMT_CHECK(Error, DefaultRange.rbegin() == DefaultRange.rend());

	// Singular iterators are explicitly invalid and compare equal to each other.
	gli::sparse_mipmap_range::iterator Singular;
	gli::sparse_mipmap_range::const_iterator SingularConst;
	SMT_CHECK(Error, !Singular.valid());
	SMT_CHECK(Error, !SingularConst.valid());
	SMT_CHECK(Error, Singular == gli::sparse_mipmap_range::iterator());
	SMT_CHECK(Error, SingularConst == gli::sparse_mipmap_range::const_iterator());

	return Error;
}

// Sparse iteration over a texture view whose level coordinate is offset from the
// underlying storage: reported numbers are local to the view while dimensions
// and addresses follow the remapped layout.
int test_sparse_over_level_view()
{
	int Error = 0;

	gli::texture2d Tex(gli::FORMAT_RGBA8_UNORM_PACK8, gli::extent2d(64, 64), 7);

	// View covering local levels 0..3 -> storage levels 2..5 (16,8,4,2).
	gli::texture View = gli::view(Tex, 2, 5);
	SMT_CHECK(Error, !View.empty());
	SMT_CHECK(Error, View.levels() == 4);
	SMT_CHECK(Error, View.base_level() == 2);
	SMT_CHECK(Error, View.extent(0).x == 16);
	SMT_CHECK(Error, View.extent(1).x == 8);
	SMT_CHECK(Error, View.extent(2).x == 4);
	SMT_CHECK(Error, View.extent(3).x == 2);

	const std::vector<size_type> ExpectedLocal = {0, 3};
	const std::vector<int> ExpectedWidths = {16, 2};
	gli::sparse_mipmap_range Range(View, {0, 3});
	SMT_CHECK(Error, Range.levels() == ExpectedLocal);
	SMT_CHECK(Error, forward_levels(Range) == ExpectedLocal);
	SMT_CHECK(Error, forward_widths(Range) == ExpectedWidths);
	SMT_CHECK(Error, reverse_levels(Range) == std::vector<size_type>{3, 0});
	SMT_CHECK(Error, reverse_widths(Range) == std::vector<int>{2, 16});

	for(gli::sparse_mipmap_range::iterator It = Range.begin(); It != Range.end(); ++It)
	{
		size_type const LocalLevel = It.level();
		size_type const AbsoluteLevel = View.base_level() + LocalLevel;

		gli::sparse_mipmap_level Entry = *It;
		gli::texture OneLevel = Entry.level_view();

		SMT_CHECK(Error, OneLevel.levels() == 1);
		SMT_CHECK(Error, OneLevel.base_level() == AbsoluteLevel);
		SMT_CHECK(Error, extent3_equal(OneLevel.extent(0), View.extent(LocalLevel)));
		SMT_CHECK(Error, extent_xy_equal(OneLevel.extent(0), Tex.extent(AbsoluteLevel)));
		SMT_CHECK(Error, OneLevel.data(0, 0, 0) == View.data(0, 0, LocalLevel));
		SMT_CHECK(Error, OneLevel.data(0, 0, 0) == Tex.data(0, 0, AbsoluteLevel));

		glm::u8vec4 const Marker = marker(40 + static_cast<unsigned int>(LocalLevel), 41, 42, 255);
		View.store<glm::u8vec4>(gli::texture::extent_type(0, 0, 0), 0, 0, LocalLevel, Marker);

		glm::u8vec4 ViaParent = Tex.load<glm::u8vec4>(gli::extent2d(0, 0), AbsoluteLevel);
		SMT_CHECK(Error, marker_equal(ViaParent, Marker));

		glm::u8vec4 ViaOneLevel = OneLevel.load<glm::u8vec4>(
			gli::texture::extent_type(0, 0, 0), 0, 0, 0);
		SMT_CHECK(Error, marker_equal(ViaOneLevel, Marker));
	}

	// A gapped selection inside the view maps to the correct absolute levels too.
	gli::sparse_mipmap_range GapRange(View, {0, 2});
	SMT_CHECK(Error, forward_widths(GapRange) == std::vector<int>{16, 4});
	{
		gli::sparse_mipmap_level First = *GapRange.begin();
		gli::sparse_mipmap_level Second = *(GapRange.begin() + 1);
		SMT_CHECK(Error, First.level() == 0 && Second.level() == 2);
		SMT_CHECK(Error, First.level_view().data(0, 0, 0) == Tex.data(0, 0, 2));
		SMT_CHECK(Error, Second.level_view().data(0, 0, 0) == Tex.data(0, 0, 4));
	}

	return Error;
}

// Cube maps: six faces per level, sparse level gaps, per-face addressing and
// reverse traversal must all stay consistent.
int test_cube_sparse_levels()
{
	int Error = 0;

	gli::texture_cube Cube(gli::FORMAT_RGBA8_UNORM_PACK8, gli::extent2d(32, 32), 4);
	SMT_CHECK(Error, Cube.faces() == 6);
	SMT_CHECK(Error, Cube.layers() == 1);
	SMT_CHECK(Error, Cube.levels() == 4);

	const std::vector<size_type> ExpectedForward = {0, 2};
	const std::vector<int> ExpectedWidths = {32, 8};

	gli::sparse_mipmap_range Range(Cube, {0, 2});
	SMT_CHECK(Error, Range.levels() == ExpectedForward);
	SMT_CHECK(Error, forward_levels(Range) == ExpectedForward);
	SMT_CHECK(Error, forward_widths(Range) == ExpectedWidths);
	SMT_CHECK(Error, reverse_levels(Range) == std::vector<size_type>{2, 0});
	SMT_CHECK(Error, reverse_widths(Range) == std::vector<int>{8, 32});

	for(gli::sparse_mipmap_range::iterator It = Range.begin(); It != Range.end(); ++It)
	{
		size_type const LevelNumber = It.level();
		int const Side = chain_side(32, LevelNumber);

		gli::sparse_mipmap_level Entry = *It;
		SMT_CHECK(Error, Entry.extent().x == Side);
		SMT_CHECK(Error, Entry.extent().y == Side);
		SMT_CHECK(Error, Entry.size() == static_cast<size_type>(Side) * Side * 4);

		gli::texture OneLevel = Entry.level_view();
		SMT_CHECK(Error, OneLevel.target() == gli::TARGET_CUBE);
		SMT_CHECK(Error, OneLevel.faces() == 6);
		SMT_CHECK(Error, OneLevel.layers() == 1);
		SMT_CHECK(Error, OneLevel.levels() == 1);
		SMT_CHECK(Error, OneLevel.extent(0).x == Side);
		SMT_CHECK(Error, OneLevel.extent(0).y == Side);

		gli::texture_cube CubeOne(OneLevel);
		for(size_type Face = 0; Face < 6; ++Face)
		{
			// Every one of the six face images of the sparse level is the real
			// storage face of that level in the cube chain.
			SMT_CHECK(Error, OneLevel.data(0, Face, 0) == Cube.data(0, Face, LevelNumber));

			glm::u8vec4 const Marker = marker(
				static_cast<unsigned int>(LevelNumber * 16 + Face + 1),
				static_cast<unsigned int>(Face * 3 + LevelNumber),
				0x50, 0xFF);
			CubeOne.store<glm::u8vec4>(gli::extent2d(0, 0), Face, 0, Marker);

			glm::u8vec4 Read = Cube.load<glm::u8vec4>(gli::extent2d(0, 0), Face, LevelNumber);
			SMT_CHECK(Error, marker_equal(Read, Marker));
		}
	}

	// Dense cube chain visits all four levels and keeps every face addressable.
	gli::sparse_mipmap_range Dense(Cube);
	SMT_CHECK(Error, forward_widths(Dense) == std::vector<int>{32, 16, 8, 4});
	for(gli::sparse_mipmap_range::iterator It = Dense.begin(); It != Dense.end(); ++It)
	{
		size_type const LevelNumber = It.level();
		gli::texture OneLevel = (*It).level_view();
		SMT_CHECK(Error, OneLevel.faces() == 6 && OneLevel.levels() == 1);
		for(size_type Face = 0; Face < 6; ++Face)
			SMT_CHECK(Error, OneLevel.data(0, Face, 0) == Cube.data(0, Face, LevelNumber));
	}

	return Error;
}

// Cube arrays: multiple layers times six faces per sparse level.
int test_cube_array_sparse_levels()
{
	int Error = 0;

	const size_type LayerCount = 2;
	gli::texture_cube_array CubeArray(
		gli::FORMAT_RGBA8_UNORM_PACK8, gli::extent2d(16, 16), LayerCount, 3);
	SMT_CHECK(Error, CubeArray.layers() == LayerCount);
	SMT_CHECK(Error, CubeArray.faces() == 6);
	SMT_CHECK(Error, CubeArray.levels() == 3);

	gli::sparse_mipmap_range Range(CubeArray, {0, 2});
	SMT_CHECK(Error, forward_levels(Range) == std::vector<size_type>{0, 2});
	SMT_CHECK(Error, forward_widths(Range) == std::vector<int>{16, 4});
	SMT_CHECK(Error, reverse_levels(Range) == std::vector<size_type>{2, 0});
	SMT_CHECK(Error, reverse_widths(Range) == std::vector<int>{4, 16});

	for(gli::sparse_mipmap_range::iterator It = Range.begin(); It != Range.end(); ++It)
	{
		size_type const LevelNumber = It.level();
		int const Side = chain_side(16, LevelNumber);

		gli::texture OneLevel = (*It).level_view();
		SMT_CHECK(Error, OneLevel.target() == gli::TARGET_CUBE_ARRAY);
		SMT_CHECK(Error, OneLevel.layers() == LayerCount);
		SMT_CHECK(Error, OneLevel.faces() == 6);
		SMT_CHECK(Error, OneLevel.levels() == 1);
		SMT_CHECK(Error, OneLevel.extent(0).x == Side);

		gli::texture_cube_array ArrayOne(OneLevel);

		for(size_type Layer = 0; Layer < LayerCount; ++Layer)
		{
			// The per-layer cube view reports the same level dimensions.
			SMT_CHECK(Error, extent_xy_equal(CubeArray[Layer].extent(LevelNumber), CubeArray.extent(LevelNumber)));

			for(size_type Face = 0; Face < 6; ++Face)
			{
				SMT_CHECK(Error, OneLevel.data(Layer, Face, 0)
					== CubeArray.data(Layer, Face, LevelNumber));

				glm::u8vec4 const Marker = marker(
					static_cast<unsigned int>(Layer * 32 + Face * 4 + LevelNumber + 1),
					static_cast<unsigned int>(Face * 10 + Layer * 5),
					0x77, 0xFF);
				ArrayOne.store<glm::u8vec4>(gli::extent2d(0, 0), Layer, Face, 0, Marker);

				glm::u8vec4 Read = CubeArray.load<glm::u8vec4>(
					gli::extent2d(0, 0), Layer, Face, LevelNumber);
				SMT_CHECK(Error, marker_equal(Read, Marker));
			}
		}
	}

	return Error;
}

// 2D arrays: several layers sharing a sparse gapped level layout.
int test_texture2d_array_sparse_levels()
{
	int Error = 0;

	const size_type LayerCount = 3;
	gli::texture2d_array Array(
		gli::FORMAT_RGBA8_UNORM_PACK8, gli::extent2d(8, 8), LayerCount, 5);
	SMT_CHECK(Error, Array.layers() == LayerCount);
	SMT_CHECK(Error, Array.faces() == 1);
	SMT_CHECK(Error, Array.levels() == 5);

	const std::vector<size_type> ExpectedForward = {0, 1, 4};
	const std::vector<int> ExpectedWidths = {8, 4, 1};

	gli::sparse_mipmap_range Range(Array, {0, 1, 4});
	SMT_CHECK(Error, Range.levels() == ExpectedForward);
	SMT_CHECK(Error, forward_levels(Range) == ExpectedForward);
	SMT_CHECK(Error, forward_widths(Range) == ExpectedWidths);
	SMT_CHECK(Error, reverse_levels(Range) == std::vector<size_type>{4, 1, 0});
	SMT_CHECK(Error, reverse_widths(Range) == std::vector<int>{1, 4, 8});

	for(gli::sparse_mipmap_range::iterator It = Range.begin(); It != Range.end(); ++It)
	{
		size_type const LevelNumber = It.level();
		int const Side = chain_side(8, LevelNumber);

		gli::texture OneLevel = (*It).level_view();
		SMT_CHECK(Error, OneLevel.target() == gli::TARGET_2D_ARRAY);
		SMT_CHECK(Error, OneLevel.layers() == LayerCount);
		SMT_CHECK(Error, OneLevel.faces() == 1);
		SMT_CHECK(Error, OneLevel.levels() == 1);
		SMT_CHECK(Error, OneLevel.extent(0).x == Side);
		SMT_CHECK(Error, (*It).size() == static_cast<size_type>(Side) * Side * 4);

		gli::texture2d_array ArrayOne(OneLevel);
		for(size_type Layer = 0; Layer < LayerCount; ++Layer)
		{
			SMT_CHECK(Error, OneLevel.data(Layer, 0, 0) == Array.data(Layer, 0, LevelNumber));

			glm::u8vec4 const Marker = marker(
				static_cast<unsigned int>(Layer * 40 + LevelNumber + 1),
				static_cast<unsigned int>(Layer * 10 + 3),
				0x99, 0xFF);
			ArrayOne.store<glm::u8vec4>(gli::extent2d(0, 0), Layer, 0, Marker);

			glm::u8vec4 Read = Array.load<glm::u8vec4>(
				gli::extent2d(0, 0), Layer, LevelNumber);
			SMT_CHECK(Error, marker_equal(Read, Marker));
		}
	}

	return Error;
}

// Explicit invalidation boundaries: data writes keep iterators valid; structural
// layout changes invalidate every outstanding iterator while freshly obtained
// iterators report the new exact valid range.
int test_iterator_invalidation_boundaries()
{
	int Error = 0;

	gli::texture2d Tex(gli::FORMAT_RGBA8_UNORM_PACK8, gli::extent2d(64, 64), 7);
	gli::sparse_mipmap_range Range(Tex, {0, 2, 4});

	// Outstanding iterators (forward, const and reverse adaptor bases).
	gli::sparse_mipmap_range::iterator BeginIt = Range.begin();
	gli::sparse_mipmap_range::iterator EndIt = Range.end();
	gli::sparse_mipmap_range::const_iterator ConstIt = Range.cbegin();
	gli::sparse_mipmap_range::reverse_iterator RBegin = Range.rbegin();
	gli::sparse_mipmap_range::reverse_iterator REnd = Range.rend();

	SMT_CHECK(Error, BeginIt.valid());
	SMT_CHECK(Error, EndIt.valid());
	SMT_CHECK(Error, ConstIt.valid());
	SMT_CHECK(Error, RBegin.base().valid());
	SMT_CHECK(Error, REnd.base().valid());
	SMT_CHECK(Error, Range.version() == 0);

	// Advancing within the unchanged layout keeps the iterator valid.
	++BeginIt;
	SMT_CHECK(Error, BeginIt.valid());
	SMT_CHECK(Error, BeginIt.level() == 2);

	// A data-only modification through shared storage does not touch the layout
	// version and must not invalidate iterators; the new data is observable.
	Tex.clear<glm::u8vec4>(glm::u8vec4(7, 7, 7, 255));
	SMT_CHECK(Error, BeginIt.valid());
	SMT_CHECK(Error, EndIt.valid());
	SMT_CHECK(Error, ConstIt.valid());
	SMT_CHECK(Error, RBegin.base().valid());

	{
		gli::sparse_mipmap_level First = *Range.begin();
		gli::texture2d First2d(First.level_view());
		glm::u8vec4 Pixel = First2d.load<glm::u8vec4>(gli::extent2d(0, 0), 0);
		SMT_CHECK(Error, marker_equal(Pixel, glm::u8vec4(7, 7, 7, 255)));
	}

	// Structural insertion bumps the version and invalidates all old iterators,
	// including the end sentinel and the reverse iterator bases.
	SMT_CHECK(Error, Range.add_level(6) == true); // layout becomes {0,2,4,6}
	SMT_CHECK(Error, Range.version() == 1);
	SMT_CHECK(Error, !BeginIt.valid());
	SMT_CHECK(Error, !EndIt.valid());
	SMT_CHECK(Error, !ConstIt.valid());
	SMT_CHECK(Error, !RBegin.base().valid());
	SMT_CHECK(Error, !REnd.base().valid());

	// Fresh iterators describe the enlarged sparse range exactly.
	SMT_CHECK(Error, forward_levels(Range) == std::vector<size_type>{0, 2, 4, 6});
	SMT_CHECK(Error, forward_widths(Range) == std::vector<int>{64, 16, 4, 1});
	{
		gli::sparse_mipmap_range::iterator NewBegin = Range.begin();
		gli::sparse_mipmap_range::iterator NewEnd = Range.end();
		SMT_CHECK(Error, NewBegin.valid() && NewEnd.valid());
		SMT_CHECK(Error, NewEnd.position() == 4);
	}

	// Structural erase invalidates iterators captured before the mutation.
	gli::sparse_mipmap_range::iterator BeforeEraseBegin = Range.begin();
	gli::sparse_mipmap_range::iterator BeforeEraseEnd = Range.end();
	SMT_CHECK(Error, Range.erase_level(2) == true); // layout becomes {0,4,6}
	SMT_CHECK(Error, Range.version() == 2);
	SMT_CHECK(Error, !BeforeEraseBegin.valid());
	SMT_CHECK(Error, !BeforeEraseEnd.valid());
	SMT_CHECK(Error, forward_levels(Range) == std::vector<size_type>{0, 4, 6});
	SMT_CHECK(Error, forward_widths(Range) == std::vector<int>{64, 4, 1});
	SMT_CHECK(Error, reverse_levels(Range) == std::vector<size_type>{6, 4, 0});

	// Duplicate insertion and erasing an absent level are no-ops: the layout
	// version is unchanged and existing iterators stay valid.
	gli::sparse_mipmap_range::iterator StableIt = Range.begin();
	SMT_CHECK(Error, StableIt.valid());
	SMT_CHECK(Error, Range.add_level(4) == false);
	SMT_CHECK(Error, Range.erase_level(99) == false);
	SMT_CHECK(Error, Range.version() == 2);
	SMT_CHECK(Error, StableIt.valid());
	SMT_CHECK(Error, StableIt.level() == 0);

	// set_levels with unsorted/duplicate input replaces and normalizes the set.
	Range.set_levels({6, 0, 4, 4, 0});
	SMT_CHECK(Error, Range.version() == 3);
	SMT_CHECK(Error, forward_levels(Range) == std::vector<size_type>{0, 4, 6});

	// clear() invalidates outstanding iterators and leaves an explicit empty range.
	gli::sparse_mipmap_range::iterator BeforeClearBegin = Range.begin();
	gli::sparse_mipmap_range::iterator BeforeClearEnd = Range.end();
	gli::sparse_mipmap_range::reverse_iterator BeforeClearRBegin = Range.rbegin();
	Range.clear();
	SMT_CHECK(Error, Range.version() == 4);
	SMT_CHECK(Error, Range.empty());
	SMT_CHECK(Error, Range.size() == 0);
	SMT_CHECK(Error, !BeforeClearBegin.valid());
	SMT_CHECK(Error, !BeforeClearEnd.valid());
	SMT_CHECK(Error, !BeforeClearRBegin.base().valid());
	SMT_CHECK(Error, Range.begin() == Range.end());
	SMT_CHECK(Error, Range.cbegin() == Range.cend());
	SMT_CHECK(Error, Range.rbegin() == Range.rend());
	SMT_CHECK(Error, std::distance(Range.begin(), Range.end()) == 0);

	// Iterators obtained after clear are valid sentinels and can be used again.
	gli::sparse_mipmap_range::iterator AfterClear = Range.begin();
	SMT_CHECK(Error, AfterClear.valid());
	SMT_CHECK(Error, AfterClear == Range.end());
	SMT_CHECK(Error, Range.add_level(3) == true);
	SMT_CHECK(Error, forward_levels(Range) == std::vector<size_type>{3});
	SMT_CHECK(Error, forward_widths(Range) == std::vector<int>{8});

	return Error;
}

int main()
{
	int Error = 0;

	Error += test_dense_chain_begin_end();
	Error += test_sparse_missing_intermediate_levels();
	Error += test_single_level_and_empty_ranges();
	Error += test_sparse_over_level_view();
	Error += test_cube_sparse_levels();
	Error += test_cube_array_sparse_levels();
	Error += test_texture2d_array_sparse_levels();
	Error += test_iterator_invalidation_boundaries();

	if(Error != 0)
		std::fprintf(stderr, "[core_sparse_mipmap] %d check(s) failed\n", Error);
	else
		std::printf("[core_sparse_mipmap] all sparse mipmap iterator checks passed\n");

	return Error;
}
