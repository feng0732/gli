// Comprehensive regression for overflow-safe texture size derivation (task 327).
#include <gli/gli.hpp>
#include <gli/core/storage_linear.hpp>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <exception>
#include <vector>

static int Errors = 0;
static void check(bool cond, const char* what)
{
    if(!cond) { printf("FAIL: %s\n", what); ++Errors; }
}

// Independent oracle: expected full-storage bytes for the documented GLI
// layout. Returns false when the total is not representable in size_t.
static bool expected_total(gli::format F, int wx, int hy, int dz,
                          size_t layers, size_t faces, size_t levels,
                          size_t& outBytes)
{
    if(wx <= 0 || hy <= 0 || dz <= 0 || layers == 0 || faces == 0 || levels == 0)
        return false;
    size_t bs = gli::block_size(F);
    gli::ivec3 be = gli::block_extent(F);
    unsigned __int128 sum = 0;
    for(size_t L = 0; L < levels; ++L)
    {
        unsigned long long e[3] = {(unsigned long long)wx, (unsigned long long)hy, (unsigned long long)dz};
        size_t bc[3];
        for(int i = 0; i < 3; ++i)
        {
            unsigned long long le = (L >= 31) ? 0 : (e[i] >> (unsigned)L);
            if(le < 1) le = 1;
            unsigned long long b = (unsigned long long)(i == 0 ? be.x : (i == 1 ? be.y : be.z));
            bc[i] = (size_t)((le + b - 1) / b);
        }
        sum += (unsigned __int128)bs * bc[0] * bc[1] * bc[2];
    }
    unsigned __int128 total = sum * (unsigned __int128)faces * (unsigned __int128)layers;
    unsigned __int128 maxsz = (unsigned __int128)std::numeric_limits<size_t>::max();
    if(total > maxsz) return false;
    outBytes = (size_t)total;
    return true;
}

static size_t expected_level_bytes(gli::format F, int wx, int hy, int dz, size_t L)
{
    size_t bs = gli::block_size(F);
    gli::ivec3 be = gli::block_extent(F);
    unsigned long long e[3] = {(unsigned long long)wx, (unsigned long long)hy, (unsigned long long)dz};
    size_t bc[3];
    for(int i = 0; i < 3; ++i)
    {
        unsigned long long le = (L >= 31) ? 0 : (e[i] >> (unsigned)L);
        if(le < 1) le = 1;
        unsigned long long b = (unsigned long long)(i == 0 ? be.x : (i == 1 ? be.y : be.z));
        bc[i] = (size_t)((le + b - 1) / b);
    }
    return bs * bc[0] * bc[1] * bc[2];
}

template<class Fn>
static bool throws_size_error(Fn fn)
{
    try { fn(); }
    catch(gli::size_error const&) { return true; }
    catch(std::exception const& e) { printf("  (unexpected exception: %s)\n", e.what()); return false; }
    catch(...) { return false; }
    return false;
}

template<class Fn>
static bool throws_any(Fn fn)
{
    try { fn(); }
    catch(...) { return true; }
    return false;
}

int main()
{
    // ---------- 1. Cross-format / odd-dimension / mip / array matrix ----------
    gli::format fmts[] = {
        gli::FORMAT_RGBA8_UNORM_PACK8,       // uncompressed 4B, block 1x1x1
        gli::FORMAT_RGB8_UNORM_PACK8,       // 3B
        gli::FORMAT_RGBA32_UINT_PACK32,      // 16B
        gli::FORMAT_RGBA64_UINT_PACK64,      // 32B
        gli::FORMAT_R5G6B5_UNORM_PACK16,    // 2B packed
        gli::FORMAT_RGB_DXT1_UNORM_BLOCK8,   // BC1 8B, 4x4
        gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16, // BC3 16B, 4x4
        gli::FORMAT_RGB_ETC2_UNORM_BLOCK8,   // ETC2 8B, 4x4
        gli::FORMAT_RGBA_ETC2_UNORM_BLOCK16,
        gli::FORMAT_RGBA_ASTC_5X4_UNORM_BLOCK16,  // ASTC 16B, 5x4
        gli::FORMAT_RGBA_ASTC_12X12_UNORM_BLOCK16,
        gli::FORMAT_RGB_PVRTC1_16X8_UNORM_BLOCK32, // PVRTC 32B, 16x8
        gli::FORMAT_R_ATI1N_UNORM_BLOCK8,
    };
    int dims[][3] = {{1,1,1},{3,3,1},{5,5,1},{9,5,1},{13,7,1},{17,15,3},{31,17,5},{7,1,1},{1,13,2}};

    for(size_t fi = 0; fi < sizeof(fmts)/sizeof(fmts[0]); ++fi)
    for(size_t di = 0; di < sizeof(dims)/sizeof(dims[0]); ++di)
    {
        int w = dims[di][0], h = dims[di][1], d = dims[di][2];
        int maxdim = w; if(h > maxdim) maxdim = h; if(d > maxdim) maxdim = d;
        size_t levels = (size_t)gli::levels(gli::extent3d(maxdim, maxdim, maxdim));
        if(levels < 1) levels = 1;
        size_t layers = (di % 3 == 0) ? 3 : 1;
        size_t faces = (di % 4 == 0) ? 6 : 1;

        size_t expected = 0;
        bool rep = expected_total(fmts[fi], w,h,d, layers, faces, levels, expected);
        if(!rep) { printf("oracle non-representable case %zu/%zu\n", fi, di); ++Errors; continue; }

        // Direct storage_linear
        {
            gli::storage_linear S(fmts[fi], gli::storage_linear::extent_type(w,h,d), layers, faces, levels);
            check(S.size() == expected, "storage total matches oracle");
            size_t faceAll = S.face_size(0, S.levels()-1);
            size_t layerAll = S.layer_size(0, S.faces()-1, 0, S.levels()-1);
            check(layerAll * layers == expected, "layer_size*layers matches oracle");
            check(faceAll * faces * layers == expected, "face_size*faces*layers matches oracle");
            for(size_t L = 0; L < levels; ++L)
            {
                size_t expL = expected_level_bytes(fmts[fi], w,h,d, L);
                check(S.level_size(L) == expL, "level_size matches layout");
                gli::extent3d bcq = S.block_count(L);
                gli::ivec3 be = gli::block_extent(fmts[fi]);
                unsigned long long e[3] = {(unsigned long long)w,(unsigned long long)h,(unsigned long long)d};
                for(int i=0;i<3;++i)
                {
                    unsigned long long le = (L>=31)?0:(e[i]>>(unsigned)L); if(le<1)le=1;
                    unsigned long long b = (unsigned long long)(i==0?be.x:(i==1?be.y:be.z));
                    size_t bc = (size_t)((le+b-1)/b);
                    check((size_t)(i==0?bcq.x:(i==1?bcq.y:bcq.z)) == bc, "block_count matches");
                }
                gli::extent3d eq = S.extent(L);
                unsigned long long le0 = (L>=31)?0:((unsigned long long)w>>L); if(le0<1)le0=1;
                check((size_t)eq.x == le0, "extent mip shift matches");
            }
        }

        // Generic texture with the same layout (target is a label for the
        // generic class; keep target-consistent dimensions for asserts).
        {
            gli::target tgt = (d > 1) ? gli::TARGET_3D
                                      : (layers > 1 ? gli::TARGET_2D_ARRAY : gli::TARGET_2D);
            gli::texture T(tgt, fmts[fi], gli::texture::extent_type(w,h,d), layers, faces, levels);
            check(T.size() == expected, "texture.size matches oracle");
            for(size_t L = 0; L < levels; ++L)
                check(T.size(L) == expected_level_bytes(fmts[fi], w,h,d, L), "texture.size(L) matches");
        }
    }

    // ---------- 2. Golden scenarios ----------
    {
        gli::texture2d T(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(2), 1);
        check(T.size() == 2*2*4, "golden 2x2 RGBA8 levels=1");
    }
    {
        gli::texture2d T(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(2));
        check(T.size() == (4+1)*4, "golden 2x2 full chain = 5 vec4");
        check(T.size(0) == 4*4 && T.size(1) == 1*4, "golden chain levels");
    }
    {
        gli::storage_linear S(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8, gli::storage_linear::extent_type(12,12,1), 1,1, gli::levels(12));
        check(S.level_size(0) == 3*3*8, "DXT1 12 l0 = 9 blocks");
        check(S.level_size(1) == 2*2*8, "DXT1 12 l1 (6->2 blocks)");
        check(S.level_size(2) == 1*1*8, "DXT1 12 l2 (3->1 block)");
        check(S.level_size(3) == 1*1*8, "DXT1 12 l3 tail");
    }
    {
        gli::texture2d T(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8, gli::texture2d::extent_type(9,5), 1);
        check(T.size() == 8*3*2, "DXT1 9x5 = 3x2 blocks");
    }
    {
        gli::texture2d_array T(gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16, gli::texture2d_array::extent_type(13,7), 4);
        size_t lv = T.levels();
        size_t exp = 0;
        bool rep = expected_total(gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16, 13,7,1, 4,1, lv, exp);
        check(rep && T.size() == exp, "DXT5 13x7 array4 full chain total");
        printf("  DXT5 13x7 array4 levels=%zu size=%zu expected=%zu\n", lv, T.size(), exp);
    }
    {
        gli::texture_cube_array T(gli::FORMAT_RGBA_ASTC_5X4_UNORM_BLOCK16, gli::texture_cube_array::extent_type(11), 2);
        size_t exp = 0;
        bool rep = expected_total(gli::FORMAT_RGBA_ASTC_5X4_UNORM_BLOCK16, 11,11,1, 2,6, T.levels(), exp);
        check(rep && T.size() == exp, "ASTC 5x4 11 cube-array2");
        printf("  ASTC cube-array levels=%zu size=%zu expected=%zu\n", T.levels(), T.size(), exp);
    }
    {
        // Odd depth 3D uncompressed with chain and array layers
        gli::texture3d T(gli::FORMAT_RGB8_UNORM_PACK8, gli::texture3d::extent_type(5,3,7));
        size_t exp = 0;
        bool rep = expected_total(gli::FORMAT_RGB8_UNORM_PACK8, 5,3,7, 1,1, T.levels(), exp);
        check(rep && T.size() == exp, "RGB8 5x3x7 3d chain");
        printf("  RGB8 5x3x7 levels=%zu size=%zu expected=%zu\n", T.levels(), T.size(), exp);
    }

    // ---------- 3. Views keep compatible addressing/sizes ----------
    {
        gli::texture2d T(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(4));
        gli::texture2d V(gli::view(T, 1, 2));
        check(V.size() == (4+1)*4, "view levels 1..2 of 4 chain");
        check(V.size(0) == 4*4 && V.size(1) == 1*4, "view level sizes");
    }
    {
        gli::texture2d_array T(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(4), 2);
        gli::texture2d_array V(gli::view(T, 1, 1, 1, 2));
        check(V.size() == (4+1)*4, "2d array view layer1 levels1..2");
    }
    {
        // View of a compressed texture subset must report the subset level bytes
        gli::texture2d T(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8, gli::texture2d::extent_type(12));
        gli::texture2d V(gli::view(T, 1, 2));
        check(V.size(0) == 2*2*8, "DXT1 view level1 = 2x2 blocks");
        check(V.size(1) == 1*1*8, "DXT1 view level2 = 1x1 block");
    }

    // ---------- 4. Invalid / overflow inputs must fail explicitly ----------
    check(throws_size_error([](){ gli::texture T(gli::TARGET_2D, gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture::extent_type(-1,4,1),1,1,1); }),
          "negative width rejected with size_error");
    check(throws_size_error([](){ gli::texture T(gli::TARGET_2D, gli::FORMAT_RGB_DXT1_UNORM_BLOCK8, gli::texture::extent_type(4,-4,1),1,1,1); }),
          "negative height + compressed rejected");
    check(throws_size_error([](){ gli::storage_linear S(gli::FORMAT_RGBA8_UNORM_PACK8, gli::storage_linear::extent_type(0,4,1),1,1,1); }),
          "zero width rejected");
    check(throws_size_error([](){ gli::storage_linear S(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8, gli::storage_linear::extent_type(4,0,1),1,1,1); }),
          "zero height + compressed rejected");
    check(throws_size_error([](){ gli::texture3d T(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture3d::extent_type(4,4,0),1); }),
          "zero depth rejected (texture3d)");
    check(throws_size_error([](){ gli::storage_linear S(gli::FORMAT_RGBA8_UNORM_PACK8, gli::storage_linear::extent_type(4,4,1),0,1,1); }),
          "zero layers rejected");
    check(throws_size_error([](){ gli::storage_linear S(gli::FORMAT_RGBA8_UNORM_PACK8, gli::storage_linear::extent_type(4,4,1),1,0,1); }),
          "zero faces rejected");
    check(throws_size_error([](){ gli::storage_linear S(gli::FORMAT_RGBA8_UNORM_PACK8, gli::storage_linear::extent_type(4,4,1),1,1,0); }),
          "zero levels rejected");
    check(throws_size_error([](){ gli::storage_linear S(static_cast<gli::format>(9999), gli::storage_linear::extent_type(4,4,1),1,1,1); }),
          "invalid format rejected");
    check(throws_size_error([](){ gli::storage_linear S(gli::FORMAT_RGBA32_UINT_PACK32, gli::storage_linear::extent_type(2147483647,2147483647,2147483647),1,1,1); }),
          "INT_MAX^3 uncompressed overflow rejected");
    check(throws_size_error([](){ gli::storage_linear S(gli::FORMAT_RGBA8_UNORM_PACK8, gli::storage_linear::extent_type(1,1,1), std::numeric_limits<size_t>::max(),1,1); }),
          "layer count overflow rejected");
    check(throws_size_error([](){ gli::storage_linear S(gli::FORMAT_RGBA8_UNORM_PACK8, gli::storage_linear::extent_type(1,1,1),1, std::numeric_limits<size_t>::max(),1); }),
          "face count overflow rejected");
    check(throws_size_error([](){ gli::storage_linear S(gli::FORMAT_RGBA8_UNORM_PACK8, gli::storage_linear::extent_type(1,1,1),1,1, std::numeric_limits<size_t>::max()); }),
          "level count overflow rejected");
    // Compressed block product: 2^29 x 2^29 blocks * 16 bytes == 2^62 bytes,
    // which is representable in size_t but impossible to allocate; the vector
    // resize must fail explicitly (bad_alloc) rather than truncate.
    check(throws_any([](){ gli::storage_linear S(gli::FORMAT_RGBA_DXT5_UNORM_BLOCK16, gli::storage_linear::extent_type(2147483647,2147483647,1),1,1,1); }),
          "compressed huge layout fails explicitly (size_error or bad_alloc)");
    check(throws_size_error([](){ gli::texture2d_array T(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d_array::extent_type(0,4), 1); }),
          "texture2d_array zero extent rejected");
    check(throws_size_error([](){ gli::texture2d T(gli::FORMAT_RGB_DXT1_UNORM_BLOCK8, gli::texture2d::extent_type(-3, 5)); }),
          "texture2d negative odd compressed rejected");

    // ---------- 5. Failure-path resource safety: valid texture after failures ----------
    {
        gli::texture2d T(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(7,5));
        size_t chain = 7*5 + 3*2 + 1*1; // 35+6+1=42 texels
        check(T.size() == chain*4, "post-failure valid size exact");
        unsigned char* p = T.data<unsigned char>();
        for(size_t i = 0; i < T.size(); ++i) p[i] = static_cast<unsigned char>(i & 0xff);
        check(p[T.size()-1] == static_cast<unsigned char>((T.size()-1) & 0xff), "full buffer usable after failures");
    }
    {
        // A failed view range must throw from the view constructor and not
        // corrupt the source storage.
        gli::texture2d T(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d::extent_type(4), 1);
        check(T.size() == 16*4, "source texture baseline size");
        bool threw = false;
        try {
            gli::texture2d V(T, T.format(), 0, 0, 0, 0, 5, 9);
            (void)V;
        }
        catch(gli::size_error const&) { threw = true; }
        check(threw, "out-of-range view constructor rejected");
        check(T.size() == 16*4, "source texture intact after failed view");
    }

    // ---------- 6b. Addressing round-trips must stay consistent with sizes ----------
    {
        // 2D array store/load across layers and mip levels (mirrors the
        // core_texture_2d_array fetch/load_store scenarios).
        gli::texture2d_array T(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture2d_array::extent_type(2, 2), 2);
        T.store<glm::u8vec4>(gli::texture2d_array::extent_type(0, 0), 1, 0, glm::u8vec4(255, 0, 0, 255));
        T.store<glm::u8vec4>(gli::texture2d_array::extent_type(1, 0), 1, 0, glm::u8vec4(255, 255, 0, 255));
        T.store<glm::u8vec4>(gli::texture2d_array::extent_type(1, 1), 1, 0, glm::u8vec4(0, 255, 0, 255));
        T.store<glm::u8vec4>(gli::texture2d_array::extent_type(0, 1), 1, 0, glm::u8vec4(0, 0, 255, 255));
        T.store<glm::u8vec4>(gli::texture2d_array::extent_type(0, 0), 1, 1, glm::u8vec4(0, 0, 0, 255));
        check(T.load<glm::u8vec4>(gli::texture2d::extent_type(1, 1), 1, 0) == glm::u8vec4(0, 255, 0, 255), "2d array store/load center");
        check(T.load<glm::u8vec4>(gli::texture2d::extent_type(0, 0), 1, 1) == glm::u8vec4(0, 0, 0, 255), "2d array mip tail store/load");
        check(T.load<glm::u8vec4>(gli::texture2d::extent_type(0, 0), 0, 0) == glm::u8vec4(0, 0, 0, 0), "other layer untouched");
    }
    {
        // True 3D addressing: 8x4x3 RGBA8, store via generic texture with z.
        gli::texture3d T(gli::FORMAT_RGBA8_UNORM_PACK8, gli::texture3d::extent_type(8, 4, 3), 1);
        for(int z = 0; z < 3; ++z)
        for(int y = 0; y < 4; ++y)
        for(int x = 0; x < 8; ++x)
        {
            glm::u8vec4 c((unsigned char)(x * 3 + y * 7 + z * 13), (unsigned char)(z * 40 + y * 11), (unsigned char)(x * 20 + z * 5), 255);
            T.store<glm::u8vec4>(gli::texture3d::extent_type(x, y, z), 0, c);
        }
        bool addrOk = true;
        for(int z = 0; z < 3; ++z)
        for(int y = 0; y < 4; ++y)
        for(int x = 0; x < 8; ++x)
        {
            glm::u8vec4 c((unsigned char)(x * 3 + y * 7 + z * 13), (unsigned char)(z * 40 + y * 11), (unsigned char)(x * 20 + z * 5), 255);
            if(T.load<glm::u8vec4>(gli::texture3d::extent_type(x, y, z), 0) != c) addrOk = false;
        }
        check(addrOk, "3D store/load addressing round-trip");
        check(T.size() == 8*4*3*4, "3D exact size");
    }
    {
        // Uncompressed 2D odd dimensions store/load via raw pointer offsets
        gli::texture2d T(gli::FORMAT_R8_UINT_PACK8, gli::texture2d::extent_type(5, 3), 1);
        unsigned char* p = T.data<unsigned char>();
        for(size_t i = 0; i < T.size(); ++i) p[i] = (unsigned char)(i + 1);
        bool ok = true;
        for(int y = 0; y < 3; ++y)
        for(int x = 0; x < 5; ++x)
        {
            unsigned char v = T.load<unsigned char>(gli::texture2d::extent_type(x, y), 0);
            size_t off = (size_t)x + (size_t)y * 5;
            if(v != (unsigned char)(off + 1)) ok = false;
        }
        check(ok, "odd 2D linear addressing matches layout");
    }

    // ---------- 6. Non-throwing detail predicate ----------
    {
        size_t total = 12345;
        bool ok = gli::detail::compute_storage_total(4, gli::ivec3(1,1,1), gli::extent3d(4,4,1), 2,1,1, total);
        check(ok && total == 4*4*4*2, "detail compute_storage_total");
        size_t dummy = 0;
        check(!gli::detail::compute_storage_total(4, gli::ivec3(1,1,1), gli::extent3d(-1,4,1), 1,1,1, dummy), "detail rejects negative");
        check(!gli::detail::compute_storage_total(16, gli::ivec3(1,1,1), gli::extent3d(INT_MAX,INT_MAX,INT_MAX), 1,1,1, dummy), "detail rejects 3D overflow");
        check(!gli::detail::compute_storage_total(16, gli::ivec3(4,4,1), gli::extent3d(INT_MAX,INT_MAX,INT_MAX), 1,1,1, dummy), "detail rejects compressed 3D overflow");
        check(gli::detail::checked_block_size(gli::FORMAT_RGBA8_UNORM_PACK8) == 4, "checked_block_size");
    }

    if(Errors == 0) printf("ALL REGRESSION CHECKS PASSED\n");
    else printf("%d CHECK(S) FAILED\n", Errors);
    return Errors ? 1 : 0;
}
