namespace gli
{
	inline storage_linear::storage_linear()
		: Layers(0)
		, Faces(0)
		, Levels(0)
		, BlockSize(0)
		, BlockCount(0)
		, BlockExtent(0)
		, Extent(0)
	{}

	inline storage_linear::storage_linear(format_type Format, extent_type const& Extent, size_type Layers, size_type Faces, size_type Levels)
		: Layers(Layers)
		, Faces(Faces)
		, Levels(Levels)
		, BlockSize(detail::checked_block_size(Format))
		, BlockCount(detail::base_block_count_or_throw(Format, Extent))
		, BlockExtent(detail::checked_block_extent(Format))
		, Extent(Extent)
	{
		// Derive the complete total with every intermediate product and the
		// block round-up checked before the assertions and before touching the
		// allocator. On overflow or illegal dimensions/counts this throws and
		// no truncated buffer is allocated, in both debug and release builds.
		size_type const TotalSize = detail::storage_total_or_throw(
			this->BlockSize, this->BlockExtent, this->Extent,
			this->Layers, this->Faces, this->Levels);

		GLI_ASSERT(Layers > 0);
		GLI_ASSERT(Faces > 0);
		GLI_ASSERT(Levels > 0);
		GLI_ASSERT(glm::all(glm::greaterThan(Extent, extent_type(0))));

		this->Data.resize(TotalSize, 0);
	}

	inline bool storage_linear::empty() const
	{
		return this->Data.empty();
	}

	inline storage_linear::size_type storage_linear::layers() const
	{
		return this->Layers;
	}

	inline storage_linear::size_type storage_linear::faces() const
	{
		return this->Faces;
	}

	inline storage_linear::size_type storage_linear::levels() const
	{
		return this->Levels;
	}

	inline storage_linear::size_type storage_linear::block_size() const
	{
		return this->BlockSize;
	}

	inline storage_linear::extent_type storage_linear::block_extent() const
	{
		return this->BlockExtent;
	}

	inline storage_linear::extent_type storage_linear::block_count(size_type Level) const
	{
		GLI_ASSERT(Level >= 0 && Level < this->Levels);

		detail::level_layout Layout;
		if(!detail::compute_level_layout(this->BlockSize, this->BlockExtent, this->Extent, Level, Layout))
			throw size_error("gli::storage_linear: block count derivation failed (invalid level or overflow)");

		return extent_type(
			static_cast<int>(Layout.BlockCountX),
			static_cast<int>(Layout.BlockCountY),
			static_cast<int>(Layout.BlockCountZ));
	}

	inline storage_linear::extent_type storage_linear::extent(size_type Level) const
	{
		GLI_ASSERT(Level >= 0 && Level < this->Levels);

		return extent_type(
			static_cast<extent_type::value_type>(detail::mip_level_extent(static_cast<size_type>(this->Extent.x), Level)),
			static_cast<extent_type::value_type>(detail::mip_level_extent(static_cast<size_type>(this->Extent.y), Level)),
			static_cast<extent_type::value_type>(detail::mip_level_extent(static_cast<size_type>(this->Extent.z), Level)));
	}

	inline storage_linear::size_type storage_linear::size() const
	{
		GLI_ASSERT(!this->empty());

		return static_cast<size_type>(this->Data.size());
	}

	inline storage_linear::data_type* storage_linear::data()
	{
		GLI_ASSERT(!this->empty());

		return &this->Data[0];
	}

	inline storage_linear::data_type const* const storage_linear::data() const
	{
		GLI_ASSERT(!this->empty());

		return &this->Data[0];
	}

	inline storage_linear::size_type storage_linear::base_offset(size_type Layer, size_type Face, size_type Level) const
	{
		GLI_ASSERT(!this->empty());
		GLI_ASSERT(Layer >= 0 && Layer < this->layers() && Face >= 0 && Face < this->faces() && Level >= 0 && Level < this->levels());

		size_type const LayerSize = this->layer_size(0, this->faces() - 1, 0, this->levels() - 1);
		size_type const FaceSize = this->face_size(0, this->levels() - 1);

		size_type BaseOffset = 0;
		size_type FactorOffset = 0;

		if(!detail::checked_mul(LayerSize, Layer, FactorOffset)
			|| !detail::checked_add(BaseOffset, FactorOffset, BaseOffset))
		{
			throw size_error("gli::storage_linear: layer offset overflow");
		}

		if(!detail::checked_mul(FaceSize, Face, FactorOffset)
			|| !detail::checked_add(BaseOffset, FactorOffset, BaseOffset))
		{
			throw size_error("gli::storage_linear: face offset overflow");
		}

		// Levels are contiguous within a face: offset of Level is the sum of
		// the sizes of levels [0, Level). The sum is derived with the same
		// checked, bound-independent layout calculation as the allocation.
		if(Level > 0)
		{
			size_type const LevelPrefix = this->face_size(0, Level - 1);
			if(!detail::checked_add(BaseOffset, LevelPrefix, BaseOffset))
				throw size_error("gli::storage_linear: level offset overflow");
		}

		return BaseOffset;
	}

	inline storage_linear::size_type storage_linear::image_offset(extent1d const& Coord, extent1d const& Extent) const
	{
		GLI_ASSERT(glm::all(glm::lessThan(Coord, Extent)));
		return static_cast<size_t>(Coord.x);
	}

	inline storage_linear::size_type storage_linear::image_offset(extent2d const& Coord, extent2d const& Extent) const
	{
		GLI_ASSERT(glm::all(glm::lessThan(Coord, Extent)));

		size_type const X = static_cast<size_type>(Coord.x);
		size_type const Y = static_cast<size_type>(Coord.y);
		size_type const ExtentX = static_cast<size_type>(Extent.x);

		size_type RowOffset = 0;
		if(!detail::checked_mul(Y, ExtentX, RowOffset)
			|| !detail::checked_add(X, RowOffset, RowOffset))
		{
			throw size_error("gli::storage_linear: 2D image offset overflow");
		}

		return RowOffset;
	}

	inline storage_linear::size_type storage_linear::image_offset(extent3d const& Coord, extent3d const& Extent) const
	{
		GLI_ASSERT(glm::all(glm::lessThan(Coord, Extent)));

		size_type const X = static_cast<size_type>(Coord.x);
		size_type const Y = static_cast<size_type>(Coord.y);
		size_type const Z = static_cast<size_type>(Coord.z);
		size_type const ExtentX = static_cast<size_type>(Extent.x);
		size_type const ExtentY = static_cast<size_type>(Extent.y);

		// Linear layout: Offset = X + Y * ExtentX + Z * ExtentX * ExtentY.
		size_type YOffset = 0;
		if(!detail::checked_mul(Y, ExtentX, YOffset))
			throw size_error("gli::storage_linear: 3D image Y offset overflow");

		size_type PlaneStride = 0;
		if(!detail::checked_mul(ExtentX, ExtentY, PlaneStride))
			throw size_error("gli::storage_linear: 3D image plane stride overflow");

		size_type ZOffset = 0;
		if(!detail::checked_mul(Z, PlaneStride, ZOffset))
			throw size_error("gli::storage_linear: 3D image Z offset overflow");

		size_type Offset = 0;
		if(!detail::checked_add(X, YOffset, Offset)
			|| !detail::checked_add(Offset, ZOffset, Offset))
		{
			throw size_error("gli::storage_linear: 3D image offset overflow");
		}

		return static_cast<storage_linear::size_type>(Offset);
	}

	inline void storage_linear::copy(
		storage_linear const& StorageSrc,
		size_t LayerSrc, size_t FaceSrc, size_t LevelSrc, extent_type const& BlockIndexSrc,
		size_t LayerDst, size_t FaceDst, size_t LevelDst, extent_type const& BlockIndexDst,
		extent_type const& BlockCount)
	{
		if(BlockCount.x < 0 || BlockCount.y < 0 || BlockCount.z < 0)
			throw size_error("gli::storage_linear::copy: negative block count");

		storage_linear::size_type const BaseOffsetSrc = StorageSrc.base_offset(LayerSrc, FaceSrc, LevelSrc);
		storage_linear::size_type const BaseOffsetDst = this->base_offset(LayerDst, FaceDst, LevelDst);
		storage_linear::data_type const* const ImageSrc = StorageSrc.data() + BaseOffsetSrc;
		storage_linear::data_type* const ImageDst = this->data() + BaseOffsetDst;

		for(size_t BlockIndexZ = 0, BlockCountZ = static_cast<size_t>(BlockCount.z); BlockIndexZ < BlockCountZ; ++BlockIndexZ)
		for(size_t BlockIndexY = 0, BlockCountY = static_cast<size_t>(BlockCount.y); BlockIndexY < BlockCountY; ++BlockIndexY)
		{
			extent_type const BlockIndex(0, BlockIndexY, BlockIndexZ);
			gli::size_t const OffsetSrc = StorageSrc.image_offset(BlockIndexSrc + BlockIndex, StorageSrc.extent(LevelSrc)) * StorageSrc.block_size();
			gli::size_t const OffsetDst = this->image_offset(BlockIndexDst + BlockIndex, this->extent(LevelDst)) * this->block_size();
			storage_linear::data_type const* const DataSrc = ImageSrc + OffsetSrc;
			storage_linear::data_type* DataDst = ImageDst + OffsetDst;

			size_type const RowBlocks = static_cast<size_type>(BlockCount.x);
			size_type CopyBytes = 0;
			if(!detail::checked_mul(this->block_size(), RowBlocks, CopyBytes))
				throw size_error("gli::storage_linear: copy row size overflow");

			memcpy(DataDst, DataSrc, CopyBytes);
		}
	}

	inline storage_linear::size_type storage_linear::level_size(size_type Level) const
	{
		GLI_ASSERT(Level >= 0 && Level < this->levels());

		detail::level_layout Layout;
		if(!detail::compute_level_layout(this->BlockSize, this->BlockExtent, this->Extent, Level, Layout))
			throw size_error("gli::storage_linear: level size derivation failed (invalid level or overflow)");

		return Layout.Bytes;
	}

	inline storage_linear::size_type storage_linear::face_size(size_type BaseLevel, size_type MaxLevel) const
	{
		GLI_ASSERT(MaxLevel >= 0 && MaxLevel < this->levels());
		GLI_ASSERT(BaseLevel >= 0 && BaseLevel < this->levels());
		GLI_ASSERT(BaseLevel <= MaxLevel);

		size_type FaceSize = 0;
		if(!detail::sum_level_bytes(
				this->BlockSize, this->BlockExtent, this->Extent,
				BaseLevel, MaxLevel, FaceSize))
		{
			throw size_error("gli::storage_linear: face size derivation failed (level sum overflow)");
		}

		return FaceSize;
	}

	inline storage_linear::size_type storage_linear::layer_size(
		size_type BaseFace, size_type MaxFace,
		size_type BaseLevel, size_type MaxLevel) const
	{
		GLI_ASSERT(MaxFace >= 0 && MaxFace < this->faces());
		GLI_ASSERT(BaseFace >= 0 && BaseFace < this->faces());
		GLI_ASSERT(MaxLevel >= 0 && MaxLevel < this->levels());
		GLI_ASSERT(BaseLevel >= 0 && BaseLevel < this->levels());

		// The size of a layer is the sum of the size of each face.
		// All the faces have the same size.
		size_type const FaceSize = this->face_size(BaseLevel, MaxLevel);

		size_type FaceCount = 0;
		if(!detail::range_count(BaseFace, MaxFace, FaceCount))
			throw size_error("gli::storage_linear: invalid face range");

		size_type LayerSize = 0;
		if(!detail::checked_mul(FaceSize, FaceCount, LayerSize))
			throw size_error("gli::storage_linear: layer size overflow");

		return LayerSize;
	}
}//namespace gli
