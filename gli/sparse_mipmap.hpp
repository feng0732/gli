/// @brief Include to iterate over the mipmap levels that actually exist in a sparse mipmap layout.
/// @file gli/sparse_mipmap.hpp
///
/// A sparse mipmap layout selects an ordered subset of the levels of a texture
/// mipmap chain. Intermediate levels may be missing (not resident, not
/// generated or deliberately skipped) but the original level numbers and the
/// dimensions of every present level remain consistent with the underlying
/// level layout. The iterators exposed by sparse_mipmap_range only visit the
/// levels listed by the sparse set; begin/end and reverse iterators give the
/// exact valid range of present levels.

#pragma once

#include "texture.hpp"

#include <algorithm>
#include <vector>
#include <initializer_list>
#include <iterator>
#include <cstddef>

namespace gli
{
	/// Handle to a single mipmap level that is present in a sparse mipmap range.
	///
	/// The handle is a lightweight value: it references the texture owned by the
	/// range and the local level number of the entry. It never points at a level
	/// that the sparse layout does not list.
	class sparse_mipmap_level
	{
	public:
		typedef texture::size_type size_type;
		typedef texture::extent_type extent_type;

		/// Create an invalid level handle.
		sparse_mipmap_level();

		/// Create a handle to Level of Texture. Level is a local level number in
		/// [0, Texture.levels()), the same coordinate used by texture::extent().
		sparse_mipmap_level(texture const& Texture, size_type Level);

		/// Return whether the handle references a non-null texture and a legal level.
		bool valid() const;

		/// Return the level number in the iterated texture layout.
		size_type level() const;

		/// Return the view dimensions (width, height, depth in texels) of the
		/// level, identical to Texture.extent(level()).
		extent_type extent() const;

		/// Return the size in bytes of one image (one layer and one face) of the
		/// level, identical to Texture.size(level()).
		size_type size() const;

		/// Return the texture that owns this level (the shared-storage copy held
		/// by the range).
		texture const& owner_texture() const;

		/// Create a one-level texture view sharing the same storage.
		/// The returned texture has exactly one level while preserving every
		/// layer and face of the original layout.
		texture level_view() const;

		bool operator==(sparse_mipmap_level const& Other) const;
		bool operator!=(sparse_mipmap_level const& Other) const;

	private:
		texture const* Texture;
		size_type Level;
	};

	/// Ordered range of the mipmap levels that actually exist in a sparse layout.
	///
	/// The range keeps a texture value (a cheap shared-storage copy, exactly like
	/// any GLI texture view) together with the sorted, deduplicated list of
	/// present local level numbers. Forward and reverse iterators traverse only
	/// that list, so missing intermediate levels are skipped without renumbering
	/// the visited levels and without changing their dimensions.
	///
	/// Structural mutations (clear(), add_level(), erase_level(), set_levels())
	/// bump an internal version and invalidate every outstanding iterator;
	/// iterator::valid()/const_iterator::valid() expose that boundary explicitly.
	/// Writing texel data through the shared storage does not alter the layout
	/// and therefore does not invalidate iterators.
	class sparse_mipmap_range
	{
	public:
		typedef texture::size_type size_type;
		typedef std::vector<size_type> level_list;

		class iterator;
		class const_iterator;

		typedef iterator iterator_type;
		typedef const_iterator const_iterator_type;
		typedef std::reverse_iterator<iterator> reverse_iterator;
		typedef std::reverse_iterator<const_iterator> const_reverse_iterator;

		/// Create an empty range with no texture and no present level.
		sparse_mipmap_range();

		/// Create a dense range visiting every level of Texture, [0, Texture.levels()).
		explicit sparse_mipmap_range(texture const& Tex);

		/// Create a sparse range from an explicit list of local level numbers.
		/// The list is sorted and deduplicated. Every listed level must be in
		/// [0, Tex.levels()).
		sparse_mipmap_range(texture const& Tex, level_list const& Levels);

		/// Create a sparse range from an initializer list, e.g. {0, 2, 5, 6}.
		sparse_mipmap_range(texture const& Tex, std::initializer_list<size_type> Levels);

		/// Return true if the range contains no present level.
		bool empty() const;

		/// Return the number of present levels visited by the iterators.
		size_type size() const;

		/// Return the number of levels defined by the underlying texture.
		size_type texture_levels() const;

		/// Return the texture (shared-storage copy) iterated by this range.
		texture const& owner_texture() const;

		/// Return the sorted, deduplicated list of present local level numbers.
		level_list const& levels() const;

		/// Return the layout version, incremented after every structural mutation.
		size_type version() const;

		/// Remove every present level. All outstanding iterators are invalidated.
		void clear();

		/// Add a level keeping the list sorted and unique.
		/// Return true if the level was inserted, false if it was already present.
		/// A duplicate changes nothing and does not invalidate iterators.
		bool add_level(size_type Level);

		/// Remove a present level.
		/// Return true if the level was removed, false if it was not listed.
		/// A missing level changes nothing and does not invalidate iterators.
		bool erase_level(size_type Level);

		/// Replace the sparse level set with Levels (sorted and deduplicated).
		void set_levels(level_list const& Levels);

		/// Replace the sparse level set with an initializer list.
		void set_levels(std::initializer_list<size_type> Levels);

		/// Forward iterator over the present levels in ascending level number order.
		iterator begin();
		iterator end();

		/// Const forward iterator over the present levels in ascending order.
		const_iterator begin() const;
		const_iterator end() const;
		const_iterator cbegin() const;
		const_iterator cend() const;

		/// Reverse iterator over the present levels in descending level number order.
		reverse_iterator rbegin();
		reverse_iterator rend();

		/// Const reverse iterator over the present levels in descending order.
		const_reverse_iterator rbegin() const;
		const_reverse_iterator rend() const;
		const_reverse_iterator crbegin() const;
		const_reverse_iterator crend() const;

	private:
		void normalize(level_list& Levels) const;

		texture Texture;
		level_list Levels;
		size_type Version;
	};

	/// Random-access iterator over the present levels of a sparse_mipmap_range.
	///
	/// The iterator position is an index into the sorted present-level list; the
	/// referenced sparse_mipmap_level carries the real (possibly non-contiguous)
	/// level number. Iterators remain valid across data writes but are invalidated
	/// by structural mutations of the owning range.
	class sparse_mipmap_range::iterator
	{
	public:
		typedef std::random_access_iterator_tag iterator_category;
		typedef sparse_mipmap_level value_type;
		typedef std::ptrdiff_t difference_type;
		typedef sparse_mipmap_level* pointer;
		typedef sparse_mipmap_level reference;

		/// Construct a singular iterator that cannot be dereferenced.
		iterator();

		/// Return the level handle at the current position (by value, so the
		/// handle remains valid after the iterator is advanced or destroyed).
		sparse_mipmap_level operator*() const;
		sparse_mipmap_level* operator->() const;

		iterator& operator++();
		iterator operator++(int);
		iterator& operator--();
		iterator operator--(int);

		iterator& operator+=(difference_type Offset);
		iterator& operator-=(difference_type Offset);
		iterator operator+(difference_type Offset) const;
		iterator operator-(difference_type Offset) const;
		difference_type operator-(iterator const& Other) const;

		sparse_mipmap_level operator[](difference_type Offset) const;

		bool operator==(iterator const& Other) const;
		bool operator!=(iterator const& Other) const;
		bool operator<(iterator const& Other) const;
		bool operator<=(iterator const& Other) const;
		bool operator>(iterator const& Other) const;
		bool operator>=(iterator const& Other) const;

		/// Return whether the iterator is singular or no longer matches the current
		/// layout version and position. The end sentinel reports valid() while it
		/// still equals the current end position.
		bool valid() const;

		/// Position of the iterator in the sorted present-level list.
		size_type position() const;

		/// Real level number currently referenced. Requires valid() and a
		/// non-end position.
		size_type level() const;

	private:
		friend class sparse_mipmap_range;
		friend class sparse_mipmap_range::const_iterator;

		iterator(sparse_mipmap_range* Owner, size_type Index, size_type Version);

		sparse_mipmap_level dereference() const;
		void refresh() const;

		sparse_mipmap_range* Owner;
		size_type Index;
		size_type Version;
		mutable sparse_mipmap_level Cache;
	};

	/// Const random-access iterator over the present levels of a sparse_mipmap_range.
	class sparse_mipmap_range::const_iterator
	{
	public:
		typedef std::random_access_iterator_tag iterator_category;
		typedef sparse_mipmap_level value_type;
		typedef std::ptrdiff_t difference_type;
		typedef sparse_mipmap_level const* pointer;
		typedef sparse_mipmap_level reference;

		/// Construct a singular iterator that cannot be dereferenced.
		const_iterator();

		/// Convert a mutable iterator to a const iterator.
		const_iterator(iterator const& Other);

		/// Return the level handle at the current position (by value).
		sparse_mipmap_level operator*() const;
		sparse_mipmap_level const* operator->() const;

		const_iterator& operator++();
		const_iterator operator++(int);
		const_iterator& operator--();
		const_iterator operator--(int);

		const_iterator& operator+=(difference_type Offset);
		const_iterator& operator-=(difference_type Offset);
		const_iterator operator+(difference_type Offset) const;
		const_iterator operator-(difference_type Offset) const;
		difference_type operator-(const_iterator const& Other) const;

		sparse_mipmap_level operator[](difference_type Offset) const;

		bool operator==(const_iterator const& Other) const;
		bool operator!=(const_iterator const& Other) const;
		bool operator<(const_iterator const& Other) const;
		bool operator<=(const_iterator const& Other) const;
		bool operator>(const_iterator const& Other) const;
		bool operator>=(const_iterator const& Other) const;

		/// Return whether the iterator is singular or no longer matches the current
		/// layout version and position.
		bool valid() const;

		/// Position of the iterator in the sorted present-level list.
		size_type position() const;

		/// Real level number currently referenced. Requires valid() and a
		/// non-end position.
		size_type level() const;

	private:
		friend class sparse_mipmap_range;

		const_iterator(sparse_mipmap_range const* Owner, size_type Index, size_type Version);

		sparse_mipmap_level dereference() const;
		void refresh() const;

		sparse_mipmap_range const* Owner;
		size_type Index;
		size_type Version;
		mutable sparse_mipmap_level Cache;
	};

	/// Build a dense range visiting every level of Texture.
	sparse_mipmap_range sparse_mipmaps(texture const& Texture);

	/// Build a sparse range from an explicit list of present level numbers.
	sparse_mipmap_range sparse_mipmaps(texture const& Texture, std::vector<size_t> Levels);
}//namespace gli

#include "./core/sparse_mipmap.inl"
