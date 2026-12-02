namespace gli
{
	// ---------------------------------------------------------------------------
	// sparse_mipmap_level

	inline sparse_mipmap_level::sparse_mipmap_level()
		: Texture(nullptr)
		, Level(0)
	{}

	inline sparse_mipmap_level::sparse_mipmap_level(texture const& Texture, size_type Level)
		: Texture(&Texture)
		, Level(Level)
	{}

	inline bool sparse_mipmap_level::valid() const
	{
		return this->Texture != nullptr && this->Level < this->Texture->levels();
	}

	inline sparse_mipmap_level::size_type sparse_mipmap_level::level() const
	{
		return this->Level;
	}

	inline sparse_mipmap_level::extent_type sparse_mipmap_level::extent() const
	{
		GLI_ASSERT(this->valid());

		return this->Texture->extent(this->Level);
	}

	inline sparse_mipmap_level::size_type sparse_mipmap_level::size() const
	{
		GLI_ASSERT(this->valid());

		return this->Texture->size(this->Level);
	}

	inline texture const& sparse_mipmap_level::owner_texture() const
	{
		GLI_ASSERT(this->Texture != nullptr);

		return *this->Texture;
	}

	inline texture sparse_mipmap_level::level_view() const
	{
		GLI_ASSERT(this->valid());

		texture const& Tex = *this->Texture;

		// The range stores a (possibly view-derived) texture whose base indices
		// are storage absolute. The sparse level number is local to that texture,
		// so the one-level view addresses BaseLevel + Level in the shared storage.
		size_type const AbsoluteLevel = Tex.base_level() + this->Level;

		return texture(
			Tex,
			Tex.target(),
			Tex.format(),
			Tex.base_layer(), Tex.max_layer(),
			Tex.base_face(), Tex.max_face(),
			AbsoluteLevel, AbsoluteLevel,
			Tex.swizzles());
	}

	inline bool sparse_mipmap_level::operator==(sparse_mipmap_level const& Other) const
	{
		return this->Texture == Other.Texture && this->Level == Other.Level;
	}

	inline bool sparse_mipmap_level::operator!=(sparse_mipmap_level const& Other) const
	{
		return !(*this == Other);
	}

	// ---------------------------------------------------------------------------
	// sparse_mipmap_range

	inline sparse_mipmap_range::sparse_mipmap_range()
		: Texture()
		, Levels()
		, Version(0)
	{}

	inline sparse_mipmap_range::sparse_mipmap_range(texture const& Tex)
		: Texture(Tex)
		, Levels()
		, Version(0)
	{
		for(size_type Level = 0, Count = this->Texture.levels(); Level < Count; ++Level)
			this->Levels.push_back(Level);
	}

	inline sparse_mipmap_range::sparse_mipmap_range(texture const& Tex, level_list const& Levels)
		: Texture(Tex)
		, Levels(Levels)
		, Version(0)
	{
		this->normalize(this->Levels);
	}

	inline sparse_mipmap_range::sparse_mipmap_range(texture const& Tex, std::initializer_list<size_type> Levels)
		: Texture(Tex)
		, Levels(Levels)
		, Version(0)
	{
		this->normalize(this->Levels);
	}

	inline void sparse_mipmap_range::normalize(level_list& Levels) const
	{
		std::sort(Levels.begin(), Levels.end());
		Levels.erase(std::unique(Levels.begin(), Levels.end()), Levels.end());

		for(level_list::const_iterator It = Levels.begin(); It != Levels.end(); ++It)
			GLI_ASSERT(*It < this->Texture.levels());
	}

	inline bool sparse_mipmap_range::empty() const
	{
		return this->Levels.empty();
	}

	inline sparse_mipmap_range::size_type sparse_mipmap_range::size() const
	{
		return this->Levels.size();
	}

	inline sparse_mipmap_range::size_type sparse_mipmap_range::texture_levels() const
	{
		return this->Texture.levels();
	}

	inline texture const& sparse_mipmap_range::owner_texture() const
	{
		return this->Texture;
	}

	inline sparse_mipmap_range::level_list const& sparse_mipmap_range::levels() const
	{
		return this->Levels;
	}

	inline sparse_mipmap_range::size_type sparse_mipmap_range::version() const
	{
		return this->Version;
	}

	inline void sparse_mipmap_range::clear()
	{
		this->Levels.clear();
		++this->Version;
	}

	inline bool sparse_mipmap_range::add_level(size_type Level)
	{
		GLI_ASSERT(Level < this->Texture.levels());

		level_list::iterator Position = std::lower_bound(this->Levels.begin(), this->Levels.end(), Level);

		if(Position != this->Levels.end() && *Position == Level)
			return false;

		this->Levels.insert(Position, Level);
		++this->Version;
		return true;
	}

	inline bool sparse_mipmap_range::erase_level(size_type Level)
	{
		level_list::iterator Position = std::find(this->Levels.begin(), this->Levels.end(), Level);

		if(Position == this->Levels.end())
			return false;

		this->Levels.erase(Position);
		++this->Version;
		return true;
	}

	inline void sparse_mipmap_range::set_levels(level_list const& Levels)
	{
		this->Levels = Levels;
		this->normalize(this->Levels);
		++this->Version;
	}

	inline void sparse_mipmap_range::set_levels(std::initializer_list<size_type> Levels)
	{
		this->Levels = Levels;
		this->normalize(this->Levels);
		++this->Version;
	}

	inline sparse_mipmap_range::iterator sparse_mipmap_range::begin()
	{
		return iterator(this, 0, this->Version);
	}

	inline sparse_mipmap_range::iterator sparse_mipmap_range::end()
	{
		return iterator(this, this->Levels.size(), this->Version);
	}

	inline sparse_mipmap_range::const_iterator sparse_mipmap_range::begin() const
	{
		return const_iterator(this, 0, this->Version);
	}

	inline sparse_mipmap_range::const_iterator sparse_mipmap_range::end() const
	{
		return const_iterator(this, this->Levels.size(), this->Version);
	}

	inline sparse_mipmap_range::const_iterator sparse_mipmap_range::cbegin() const
	{
		return this->begin();
	}

	inline sparse_mipmap_range::const_iterator sparse_mipmap_range::cend() const
	{
		return this->end();
	}

	inline sparse_mipmap_range::reverse_iterator sparse_mipmap_range::rbegin()
	{
		return reverse_iterator(this->end());
	}

	inline sparse_mipmap_range::reverse_iterator sparse_mipmap_range::rend()
	{
		return reverse_iterator(this->begin());
	}

	inline sparse_mipmap_range::const_reverse_iterator sparse_mipmap_range::rbegin() const
	{
		return const_reverse_iterator(this->cend());
	}

	inline sparse_mipmap_range::const_reverse_iterator sparse_mipmap_range::rend() const
	{
		return const_reverse_iterator(this->cbegin());
	}

	inline sparse_mipmap_range::const_reverse_iterator sparse_mipmap_range::crbegin() const
	{
		return this->rbegin();
	}

	inline sparse_mipmap_range::const_reverse_iterator sparse_mipmap_range::crend() const
	{
		return this->rend();
	}

	// ---------------------------------------------------------------------------
	// sparse_mipmap_range::iterator

	inline sparse_mipmap_range::iterator::iterator()
		: Owner(nullptr)
		, Index(0)
		, Version(0)
		, Cache()
	{}

	inline sparse_mipmap_range::iterator::iterator(sparse_mipmap_range* Owner, size_type Index, size_type Version)
		: Owner(Owner)
		, Index(Index)
		, Version(Version)
		, Cache()
	{}

	inline sparse_mipmap_level sparse_mipmap_range::iterator::dereference() const
	{
		GLI_ASSERT(this->Owner != nullptr);
		GLI_ASSERT(this->Index < this->Owner->Levels.size());

		return sparse_mipmap_level(this->Owner->Texture, this->Owner->Levels[this->Index]);
	}

	inline void sparse_mipmap_range::iterator::refresh() const
	{
		this->Cache = this->dereference();
	}

	inline sparse_mipmap_level sparse_mipmap_range::iterator::operator*() const
	{
		return this->dereference();
	}

	inline sparse_mipmap_level* sparse_mipmap_range::iterator::operator->() const
	{
		this->refresh();
		return &this->Cache;
	}

	inline sparse_mipmap_range::iterator& sparse_mipmap_range::iterator::operator++()
	{
		GLI_ASSERT(this->Owner != nullptr && this->Index < this->Owner->Levels.size());

		++this->Index;
		return *this;
	}

	inline sparse_mipmap_range::iterator sparse_mipmap_range::iterator::operator++(int)
	{
		iterator Temp(*this);
		++(*this);
		return Temp;
	}

	inline sparse_mipmap_range::iterator& sparse_mipmap_range::iterator::operator--()
	{
		GLI_ASSERT(this->Owner != nullptr && this->Index > 0);

		--this->Index;
		return *this;
	}

	inline sparse_mipmap_range::iterator sparse_mipmap_range::iterator::operator--(int)
	{
		iterator Temp(*this);
		--(*this);
		return Temp;
	}

	inline sparse_mipmap_range::iterator& sparse_mipmap_range::iterator::operator+=(difference_type Offset)
	{
		GLI_ASSERT(this->Owner != nullptr);

		this->Index = static_cast<size_type>(static_cast<difference_type>(this->Index) + Offset);
		return *this;
	}

	inline sparse_mipmap_range::iterator& sparse_mipmap_range::iterator::operator-=(difference_type Offset)
	{
		return *this += -Offset;
	}

	inline sparse_mipmap_range::iterator sparse_mipmap_range::iterator::operator+(difference_type Offset) const
	{
		iterator Result(*this);
		Result += Offset;
		return Result;
	}

	inline sparse_mipmap_range::iterator sparse_mipmap_range::iterator::operator-(difference_type Offset) const
	{
		iterator Result(*this);
		Result -= Offset;
		return Result;
	}

	inline sparse_mipmap_range::iterator::difference_type sparse_mipmap_range::iterator::operator-(iterator const& Other) const
	{
		return static_cast<difference_type>(this->Index) - static_cast<difference_type>(Other.Index);
	}

	inline sparse_mipmap_level sparse_mipmap_range::iterator::operator[](difference_type Offset) const
	{
		iterator Result(*this);
		Result += Offset;
		return Result.dereference();
	}

	inline bool sparse_mipmap_range::iterator::operator==(iterator const& Other) const
	{
		return this->Owner == Other.Owner && this->Index == Other.Index;
	}

	inline bool sparse_mipmap_range::iterator::operator!=(iterator const& Other) const
	{
		return !(*this == Other);
	}

	inline bool sparse_mipmap_range::iterator::operator<(iterator const& Other) const
	{
		return this->Owner == Other.Owner && this->Index < Other.Index;
	}

	inline bool sparse_mipmap_range::iterator::operator<=(iterator const& Other) const
	{
		return *this == Other || *this < Other;
	}

	inline bool sparse_mipmap_range::iterator::operator>(iterator const& Other) const
	{
		return Other < *this;
	}

	inline bool sparse_mipmap_range::iterator::operator>=(iterator const& Other) const
	{
		return Other <= *this;
	}

	inline bool sparse_mipmap_range::iterator::valid() const
	{
		return this->Owner != nullptr
			&& this->Version == this->Owner->Version
			&& this->Index <= this->Owner->Levels.size();
	}

	inline sparse_mipmap_range::size_type sparse_mipmap_range::iterator::position() const
	{
		return this->Index;
	}

	inline sparse_mipmap_range::size_type sparse_mipmap_range::iterator::level() const
	{
		GLI_ASSERT(this->valid() && this->Index < this->Owner->Levels.size());

		return this->Owner->Levels[this->Index];
	}

	// ---------------------------------------------------------------------------
	// sparse_mipmap_range::const_iterator

	inline sparse_mipmap_range::const_iterator::const_iterator()
		: Owner(nullptr)
		, Index(0)
		, Version(0)
		, Cache()
	{}

	inline sparse_mipmap_range::const_iterator::const_iterator(sparse_mipmap_range const* Owner, size_type Index, size_type Version)
		: Owner(Owner)
		, Index(Index)
		, Version(Version)
		, Cache()
	{}

	inline sparse_mipmap_range::const_iterator::const_iterator(iterator const& Other)
		: Owner(Other.Owner)
		, Index(Other.Index)
		, Version(Other.Version)
		, Cache()
	{}

	inline sparse_mipmap_level sparse_mipmap_range::const_iterator::dereference() const
	{
		GLI_ASSERT(this->Owner != nullptr);
		GLI_ASSERT(this->Index < this->Owner->Levels.size());

		return sparse_mipmap_level(this->Owner->Texture, this->Owner->Levels[this->Index]);
	}

	inline void sparse_mipmap_range::const_iterator::refresh() const
	{
		this->Cache = this->dereference();
	}

	inline sparse_mipmap_level sparse_mipmap_range::const_iterator::operator*() const
	{
		return this->dereference();
	}

	inline sparse_mipmap_level const* sparse_mipmap_range::const_iterator::operator->() const
	{
		this->refresh();
		return &this->Cache;
	}

	inline sparse_mipmap_range::const_iterator& sparse_mipmap_range::const_iterator::operator++()
	{
		GLI_ASSERT(this->Owner != nullptr && this->Index < this->Owner->Levels.size());

		++this->Index;
		return *this;
	}

	inline sparse_mipmap_range::const_iterator sparse_mipmap_range::const_iterator::operator++(int)
	{
		const_iterator Temp(*this);
		++(*this);
		return Temp;
	}

	inline sparse_mipmap_range::const_iterator& sparse_mipmap_range::const_iterator::operator--()
	{
		GLI_ASSERT(this->Owner != nullptr && this->Index > 0);

		--this->Index;
		return *this;
	}

	inline sparse_mipmap_range::const_iterator sparse_mipmap_range::const_iterator::operator--(int)
	{
		const_iterator Temp(*this);
		--(*this);
		return Temp;
	}

	inline sparse_mipmap_range::const_iterator& sparse_mipmap_range::const_iterator::operator+=(difference_type Offset)
	{
		GLI_ASSERT(this->Owner != nullptr);

		this->Index = static_cast<size_type>(static_cast<difference_type>(this->Index) + Offset);
		return *this;
	}

	inline sparse_mipmap_range::const_iterator& sparse_mipmap_range::const_iterator::operator-=(difference_type Offset)
	{
		return *this += -Offset;
	}

	inline sparse_mipmap_range::const_iterator sparse_mipmap_range::const_iterator::operator+(difference_type Offset) const
	{
		const_iterator Result(*this);
		Result += Offset;
		return Result;
	}

	inline sparse_mipmap_range::const_iterator sparse_mipmap_range::const_iterator::operator-(difference_type Offset) const
	{
		const_iterator Result(*this);
		Result -= Offset;
		return Result;
	}

	inline sparse_mipmap_range::const_iterator::difference_type sparse_mipmap_range::const_iterator::operator-(const_iterator const& Other) const
	{
		return static_cast<difference_type>(this->Index) - static_cast<difference_type>(Other.Index);
	}

	inline sparse_mipmap_level sparse_mipmap_range::const_iterator::operator[](difference_type Offset) const
	{
		const_iterator Result(*this);
		Result += Offset;
		return Result.dereference();
	}

	inline bool sparse_mipmap_range::const_iterator::operator==(const_iterator const& Other) const
	{
		return this->Owner == Other.Owner && this->Index == Other.Index;
	}

	inline bool sparse_mipmap_range::const_iterator::operator!=(const_iterator const& Other) const
	{
		return !(*this == Other);
	}

	inline bool sparse_mipmap_range::const_iterator::operator<(const_iterator const& Other) const
	{
		return this->Owner == Other.Owner && this->Index < Other.Index;
	}

	inline bool sparse_mipmap_range::const_iterator::operator<=(const_iterator const& Other) const
	{
		return *this == Other || *this < Other;
	}

	inline bool sparse_mipmap_range::const_iterator::operator>(const_iterator const& Other) const
	{
		return Other < *this;
	}

	inline bool sparse_mipmap_range::const_iterator::operator>=(const_iterator const& Other) const
	{
		return Other <= *this;
	}

	inline bool sparse_mipmap_range::const_iterator::valid() const
	{
		return this->Owner != nullptr
			&& this->Version == this->Owner->Version
			&& this->Index <= this->Owner->Levels.size();
	}

	inline sparse_mipmap_range::size_type sparse_mipmap_range::const_iterator::position() const
	{
		return this->Index;
	}

	inline sparse_mipmap_range::size_type sparse_mipmap_range::const_iterator::level() const
	{
		GLI_ASSERT(this->valid() && this->Index < this->Owner->Levels.size());

		return this->Owner->Levels[this->Index];
	}

	// ---------------------------------------------------------------------------
	// Free helpers

	inline sparse_mipmap_range sparse_mipmaps(texture const& Texture)
	{
		return sparse_mipmap_range(Texture);
	}

	inline sparse_mipmap_range sparse_mipmaps(texture const& Texture, std::vector<size_t> Levels)
	{
		return sparse_mipmap_range(Texture, Levels);
	}
}//namespace gli
