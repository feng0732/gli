# 立方体纹理面顺序与坐标变换技术报告

**对象仓库**：`/srv/fb2/feng0732/0329-gli-9-b2b256da`（GLI — OpenGL Image，`GLI_VERSION "0.8.3"`，见 `CMakeLists.txt:5`；HEAD `3542f88`）
**报告日期**：2026-12-02
**分析范围**：`gli/` 中立方体纹理的存储布局、六个面的索引顺序、方向→面→坐标变换、相邻面拼接关系，以及当前实现中可复现的接缝/镜像触发条件。
**验收重点**：立方体纹理面顺序与坐标变换。

> 本报告每条结论都给出**源码位置（`文件:行号`）**与**数值坐标/可执行复算**。配套验证程序与解析脚本在分析机 `/tmp/cube_report/`（`cube_verify.cpp`、`parse_cube_data.py`、`verify_output.txt`）；报告附录 A 给出自包含的核心变换代码，第 1.2 节给出复现命令。所有数值均由本机 `g++ 13.3.0` 实际编译运行 GLI 头文件与独立解析脚本得到，未使用容器。

---

## 0. 结论速览（TL;DR）

1. **GLI 内部立方体的面索引顺序固定为 `Face 0..5 = +X, -X, +Y, -Y, +Z, -Z`**。该顺序由 DDS `DDSCAPS2_CUBEMAP_*` 标志枚举（`gli/core/load_dds.inl:11-26`）、DDS 写出时写入的 `DDSCAPS2_CUBEMAP_ALLFACES`（`gli/core/save_dds.inl:102-106`）、KTX 的 `NumberOfFaces=6` 双层循环（`gli/core/load_ktx.inl:86-95`、`gli/core/save_ktx.inl:71-84`）以及测试调色板（`test/core/core_texture_cube_array.cpp:209-234`）四方互证；与 OpenGL 立方体贴图目标枚举 `GL_TEXTURE_CUBE_MAP_POSITIVE_X=0x8515` 起的连续顺序一致（GLI 只翻译了目标基址 `GL_TEXTURE_CUBE_MAP=0x8513`，见 `gli/gl.hpp:308`）。
2. **存储布局是 Layer 主序 → Face 主序 → Level（mip 链连续）→ 行主序像素**：`BaseOffset = LayerSize*Layer + FaceSize*Face + Σ level_size(l)`（`gli/core/storage_linear.inl:95-108`），面内像素偏移 `Coord.x + Coord.y*Extent.x`（`gli/core/storage_linear.inl:116-120`）。即 `TexelCoord(x,y)` 的 `y=0` 是该面数据块的**第一字节行**。
3. **GLI 0.8.3 不提供 3D 方向→面的映射器**：`sampler_cube::texture_lod` 的签名是「2D 归一化坐标 + 显式 `Face`」（`gli/sampler_cube.hpp:45`、`gli/core/sampler_cube.inl:53-62`），全库 grep 不存在 `dir_to_face` 之类函数。方向变换是**调用方/图形驱动的契约**。本报告第 4 节给出与 GLI 面序严格一致的标准（OpenGL 规范）变换表与逐面轴向推导，并用程序复算全部 12 条边的边界坐标。
4. **跨面拼接在标准变换下有确定的反转/恒等关系**（第 5 节总表）。例如 `+X/+Z` 边：F0(`+X`) 的 `u=0` 列与 F4(`+Z`) 的 `u=1` 列相接，两侧 `v=(1-y)/2` **完全同号**；而 `+X/+Y` 边满足 `u_F0 + v_F2 = 1`（**坐标反转**）。
5. **当前实现造成接缝/镜像的具体条件**（第 6 节，均含源码锚点与数值复算）：
   - **C1** 调用方自带方向表的符号/分母错误（负轴面 F1/F3/F5 最易踩 `|ma|` 陷阱）→ 同一方向被送到**对边**纹素；数值例：`d=(-1,0,+1)` 在 F1 正确落点 `(7,4)`（边 `-X/+Z`），错误的「带符号分母」表落点 `(0,4)`（几何上是边 `-X/-Z`）。
   - **C2** `sampler_cube` 滤波只在**单个 Face 内**进行（`gli/core/sampler_cube.inl:59-61` → `DIMENSION_2D` 滤波器），mipmap 也**逐面独立生成**（`gli/core/sampler_cube.inl:80-81`），没有任何跨 12 条边的纹素混合 → 边界两侧一旦有 1 纹素级朝向/内容偏差就直接暴露为接缝，mip 级尤其明显。
   - **C3** `gli::flip(texture_cube)` 对**每个面做相同的逐行垂直反转**、不做逐面旋转/面重排（`gli/core/flip.inl:227-248` + `6-20`）。程序全量验证 `Flip[F](x,y)==Orig[F](x,7-y)`（6×8×8 纹素全 TRUE）；把它施加到已按标准方向摆放的立方体上，**12 条边中有 8 条的边中点在翻转后从相邻两面读到不同的立方体边内容**（第 6.3 节表），必然产生接缝/镜像；其余 4 条边虽保持配对但沿边方向被反转。
   - **C4** DDS 加载是**整块 `memcpy`、零朝向转换**（`gli/core/load_dds.inl:298`），面数按标志位 `popcount` 分配（`load_dds.inl:280-284`）；DDS 源自 D3D 约定、KTX 源自 OpenGL 约定，GLI 不在容器间做面内轴向归一化；而 `save_dds` 对任何 6 面立方体都无条件打上 `DDSCAPS2_CUBEMAP_ALLFACES`（`save_dds.inl:104-105`）并按 GLI 槽序原样写出——内容朝向与声明约定不符时，下游按标准表采样即镜像。
   - **C5** wrap 模式只作用于单面 2D 坐标（`sampler_cube.inl:59`），`WRAP_REPEAT/MIRROR_*` 不会跨面；`WRAP_CLAMP_TO_EDGE` 在 `u=1/v=1` 只取本面最后一列/行纹素。
   - **C6** 仓库测试与随库数据**不覆盖面内朝向**：立方体测试全部用纯色面或字节往返比较（`test/core/core_texture_cube.cpp:218-244`、`core_texture_cube_array.cpp:230-243`）；随库 `cube_rgba8_unorm.dds/.ktx` 是 **1×1** 纹素，无法暴露任何轴向翻转；`core_flip.cpp` 根本没有 `texture_cube` 的 flip 用例（`test/core/core_flip.cpp` 全文仅 2D/2D_array）。另有一处复制粘贴：`core_texture_cube.cpp:80-87` 的第 5 面颜色与第 2 面同为黄色 `(255,255,0)`。

---

## 1. 分析范围与可复现方法

### 1.1 版本与关键文件

| 项 | 位置 |
|---|---|
| GLI 版本 | `CMakeLists.txt:5` → `set(GLI_VERSION "0.8.3")` |
| 面索引/存储 | `gli/texture_cube.hpp`、`gli/core/texture_cube.inl`、`gli/core/storage_linear.inl`、`gli/target.hpp:9-20` |
| 方向采样（单面） | `gli/sampler_cube.hpp`、`gli/core/sampler_cube.inl`、`gli/core/coord.hpp`、`gli/core/filter_compute.hpp`、`gli/core/sampler.inl` |
| DDS 面顺序 IO | `gli/core/load_dds.inl`、`gli/core/save_dds.inl` |
| KTX 面顺序 IO | `gli/core/load_ktx.inl`、`gli/core/save_ktx.inl` |
| 翻转 | `gli/core/flip.inl`、`gli/core/flip.hpp` |
| 测试/数据证据 | `test/core/core_texture_cube.cpp`、`test/core/core_texture_cube_array.cpp`、`test/core/core_flip.cpp`、`data/cube_rgba8_unorm.dds`、`data/cube_rgba8_unorm.ktx` |
| 外部规范对照 | OpenGL `GL_EXT_texture_cube_map` 方向表（NVIDIA 镜像）；Microsoft Learn《DDS File Layout for Cubic Environment Maps》《Cubic Environment Mapping (Direct3D 9)》 |

### 1.2 复现实验（任何人可重跑）

分析机上创建了两个独立脚本（不修改仓库源码）：

```bash
REPO=/srv/fb2/feng0732/0329-gli-9-b2b256da
mkdir -p /tmp/cube_report && cd /tmp/cube_report
# (1) 独立解析随库 DDS/KTX 头部与逐面像素（Python，隔离模式）
python3 -I parse_cube_data.py \
  $REPO/data/cube_rgba8_unorm.dds \
  $REPO/data/cube_rgba8_unorm.ktx
# (2) C++ 验证程序：用 GLI 自身加载数据文件 + 变换表 + 12 边表 + flip 审计
g++ -std=c++11 -O2 \
  -I$REPO -I$REPO/external \
  cube_verify.cpp -o cube_verify
./cube_verify | tee verify_output.txt
```

编译仅需仓库自带头文件与 `external/glm`（裁剪版 GLM，`g++ 13.3.0` 下通过）。程序七个输出段 A–G 的关键结果已摘入下文；完整输出存档于 `/tmp/cube_report/verify_output.txt`（200 行）。独立冒烟程序确认 GLI 存储尺寸公式：2×2、1 级、`RGBA8_UINT` 的 `texture_cube` `size()==96`（= 6 面 × 4 纹素 × 4 字节）。

### 1.3 结论的证据边界

- 「面顺序/存储/IO/flip/采样器行为」是**本仓库源码的直接事实**，并有可执行输出佐证。
- 「方向→(Face,u,v) 公式」不是 GLI 代码（GLI 刻意把方向映射留给调用方/GL 驱动），而是**与 GLI 面序一致的行业标准约定**（OpenGL 规范表，第 4.2 节给出原文行号）。本报告所有拼接表都由该公式经程序逐点计算，不依赖手工目测。
- DDS/D3D 面内朝向与 GL 约定的**符号差异**在第 6.4 节按「条件性风险 + 数值机制」陈述，并用第 6.1 节的错误表对比量化；不把某一厂商工具的具体朝向表冒充为本仓库结论。

---

## 2. GLI 立方体纹理的存储模型

### 2.1 对象构造：1 个 layer、6 个 face

`texture_cube` 的两个构造函数都把面数硬编码为 `6`、层数为 `1`：

```cpp
// gli/core/texture_cube.inl:6-12
inline texture_cube::texture_cube(format_type Format, extent_type const& Extent, swizzles_type const& Swizzles)
    : texture(TARGET_CUBE, Format, texture::extent_type(Extent, 1), 1, 6, gli::levels(Extent), Swizzles)
{}
inline texture_cube::texture_cube(format_type Format, extent_type const& Extent, size_type Levels, ...)
    : texture(TARGET_CUBE, Format, texture::extent_type(Extent, 1), 1, 6, Levels, Swizzles)
{}
```

目标枚举数值（`gli/target.hpp:11-19`）：`TARGET_CUBE = 7`、`TARGET_CUBE_ARRAY = 8`——验证程序 A 段打印 `target=TARGET_CUBE_ARRAY(8)`，与数据文件被识别为**立方体数组（2 layer）**一致（见 3.3）。

`operator[](Face)` 返回该面的 `texture2d` 视图，且断言 `Face < faces()`（`gli/core/texture_cube.inl:48-57`）；`load/store` 把 2D 坐标补成 3D、固定 `Layer=0` 转发给通用 `texture`（`texture_cube.inl:64-74`）：

```cpp
this->texture::load<gen_type>(texture::extent_type(TexelCoord, 0), 0, Face, Level);
```

### 2.2 线性存储布局与偏移公式

`storage_linear` 的总缓冲按 `Layers × Faces × Levels` 分配（`gli/core/storage_linear.inl:27`）。任一面/层/级的基址：

```cpp
// gli/core/storage_linear.inl:95-108
size_type const LayerSize = this->layer_size(0, this->faces() - 1, 0, this->levels() - 1);
size_type const FaceSize  = this->face_size(0, this->levels() - 1);
size_type BaseOffset = LayerSize * Layer + FaceSize * Face;          // ← Face 是线性第二维
for (size_type LevelIndex = 0; LevelIndex < Level; ++LevelIndex)
    BaseOffset += this->level_size(LevelIndex);                     // ← 面内 mip 链连续
```

面内像素（块）偏移：

```cpp
// gli/core/storage_linear.inl:116-120  （2D，未压缩格式 block_size=每纹素字节数）
return static_cast<size_t>(Coord.x + Coord.y * Extent.x);
```

因此字节偏移为：

```
byte_offset(L, F, Lv, x, y) = base_offset(L,F,Lv)*blockSize
                            + (x + y * W(Level)) * blockSize
```

**状态转移/顺序**（单 layer、多级时的线性字节流）：

```
[L0: F0-L0 | F0-L1 | … | F0-Lm | F1-L0 | F1-L1 | … | F5-Lm] [L1: …]
└────────────── Face 0（+X）整段（含全部 mip）──────────────┘
```

这与 Microsoft 对传统 DDS 立方体的磁盘布局描述逐字一致：*"The faces are written in the order: positive x, negative x, positive y, negative y, positive z, negative z … Each face is written with its main image, followed by any mipmap levels."*（[Microsoft DDS Cubic Environment Maps](https://learn.microsoft.com/en-us/windows/win32/direct3ddds/dds-file-layout-for-cubic-environment-maps)）。

### 2.3 两种容器加载路径的布局差异（重要）

- **DDS：一次性整块 memcpy**。`load_dds` 按头部分配 `Texture(Layers=max(ArraySize,1), FaceCount, MipMapCount)`（`load_dds.inl:290-293`），随后：

  ```cpp
  // gli/core/load_dds.inl:295-298
  std::size_t const SourceSize = Offset + Texture.size();
  GLI_ASSERT(SourceSize == Size);
  std::memcpy(Texture.data(), Data + Offset, Texture.size());
  ```

  它**依赖** DDS 的「面主序 + 每面 mip 连续」恰好等于 GLI 的内存布局（2.2），且**不做任何面重排或朝向变换**。`FaceCount` 的求法（`load_dds.inl:280-284`）：

  ```cpp
  size_t FaceCount = 1;
  if (Header.CubemapFlags & detail::DDSCAPS2_CUBEMAP)
      FaceCount = int(glm::bitCount(Header.CubemapFlags & detail::DDSCAPS2_CUBEMAP_ALLFACES));
  else if (Header10.MiscFlag & detail::D3D10_RESOURCE_MISC_TEXTURECUBE)
      FaceCount = 6;
  ```

  注意 `DDSCAPS2_CUBEMAP_ALLFACES` 的值是六个面标志的或 `= 0xFC00`（`load_dds.inl:25`），**不含** `DDSCAPS2_CUBEMAP=0x200`；随库文件的 `CubemapFlags=0xFE00 = 0xFC00|0x200`，故 `popcount` 恰为 6。

- **KTX：逐 Level/Layer/Face 拷贝并按 4 字节对齐推进**（`load_ktx.inl:82-95`）：

  ```cpp
  for (Level …) { Offset += sizeof(uint32_t);            // 跳过每级 imageSize
      for (Layer …) for (Face …) {
          FaceSize = Texture.size(Level);
          std::memcpy(Texture.data(Layer, Face, Level), Data + Offset, FaceSize);
          Offset += std::max(BlockSize, glm::ceilMultiple(FaceSize, 4));
      } }
  ```

  KTX 磁盘是**级主序**（每级一个 imageSize，级内 Layer×Face），GLI 靠逐图像拷贝把它打散到自己的**面主序**布局中。写出端同构（`save_ktx.inl:66-87`）。

- **DDS 写出**：6 面时无条件置全脸标志并把 GLI 线性缓冲原样写出（`save_dds.inl:102-106`、`124`）：

  ```cpp
  if (Texture.faces() > 1) {
      GLI_ASSERT(Texture.faces() == 6);
      Header.CubemapFlags |= detail::DDSCAPS2_CUBEMAP_ALLFACES | detail::DDSCAPS2_CUBEMAP;
  }
  …
  std::memcpy(&Memory[0] + Offset, Texture.data(), Texture.size());
  ```

  DX10 扩展头里 `MiscFlag = faces()>1 ? D3D10_RESOURCE_MISC_TEXTURECUBE(0x4) : 0`、`ArraySize = layers()`（`save_dds.inl:117-119`）。

---

## 3. 六个面的存储顺序

### 3.1 面索引主表（本报告的基准映射）

| GLI `Face` 索引 | 轴语义 | DDS caps2 标志（`load_dds.inl:14-19`） | 标志位值 | KTX/GL 顺序 | GL 枚举（行业约定） |
|---:|---|---|---:|---|---|
| **0** | **+X**（正 X 面） | `DDSCAPS2_CUBEMAP_POSITIVEX` | `0x00000400` | 第 1 个 face | `GL_TEXTURE_CUBE_MAP_POSITIVE_X = 0x8515` |
| **1** | **−X**（负 X 面） | `DDSCAPS2_CUBEMAP_NEGATIVEX` | `0x00000800` | 第 2 个 | `…_NEGATIVE_X = 0x8516` |
| **2** | **+Y**（正 Y 面） | `DDSCAPS2_CUBEMAP_POSITIVEY` | `0x00001000` | 第 3 个 | `…_POSITIVE_Y = 0x8517` |
| **3** | **−Y**（负 Y 面） | `DDSCAPS2_CUBEMAP_NEGATIVEY` | `0x00002000` | 第 4 个 | `…_NEGATIVE_Y = 0x8518` |
| **4** | **+Z**（正 Z 面） | `DDSCAPS2_CUBEMAP_POSITIVEZ` | `0x00004000` | 第 5 个 | `…_POSITIVE_Z = 0x8519` |
| **5** | **−Z**（负 Z 面） | `DDSCAPS2_CUBEMAP_NEGATIVEZ` | `0x00008000` | 第 6 个 | `…_NEGATIVE_Z = 0x851A` |

GLI 源码中**没有**把 `Face+i` 直接映射到 `0x8515+i` 的代码（0.8.3 的 `gli::gl` 只是格式/目标枚举翻译表，`gli/core/gl.inl:307-321` 仅翻译 target 基址；库内不含 GL 上传调用）。上述索引语义是由「GLI 读写的两种容器的规范顺序 + 库内标志/循环/测试」共同锁定的约定；`gli/gl.hpp:308` 的 `TARGET_CUBE = 0x8513`（`GL_TEXTURE_CUBE_MAP`）佐证 GLI 面向的正是这套 GL 立方体枚举体系。

### 3.2 源码证据链（四处独立一致）

1. **DDS 读**：标志枚举按 `+X,-X,+Y,-Y,+Z,-Z` 升位定义（`load_dds.inl:11-26`）；目标判定见 `load_dds.inl:120-128`。
2. **DDS 写**：6 面时写入 `ALLFACES|CUBEMAP`（`save_dds.inl:102-106`），而 `ALLFACES` 的位排列正是同一顺序（`load_dds.inl:23-26`）。
3. **KTX 读写**：`NumberOfFaces>1` → `TARGET_CUBE`（`load_ktx.inl:29-37`）；数据循环 `Face=0..Faces-1` 的物理顺序即 KTX 规范的立方体顺序；写出时 `Header.NumberOfFaces = is_target_cube(Target) ? faces() : 1`（`save_ktx.inl:60`）。
4. **库内测试图案**：`test/core/core_texture_cube_array.cpp:209-234` 用一个 `2 layer × 6 face × 1×1` 的 `RGBA8_UNORM` 立方体数组，按 `Layer→Face` 顺序填入两张调色板并保存为 `cube_rgba8_unorm.ktx/.dds`：

   ```cpp
   // test/core/core_texture_cube_array.cpp:209-227
   glm::u8vec4 const Color[][6] = {
     { (255,0,0,255), (255,127,0,255), (255,255,0,255),
       (0,255,0,255),  (0,255,255,255),(0,0,255,255) },          // L0: F0..F5
     { (255,127,127,255),(255,191,127,255),(255,255,127,255),
       (127,255,127,255),(127,255,255,255),(127,127,255,255) }   // L1: F0..F5
   };
   gli::texture_cube_array Texture(FORMAT_RGBA8_UNORM_PACK8, extent_type(1), 2);
   for (Layer …) for (Face …) Texture[Layer][Face].clear<u8vec4>(Color[Layer][Face]);
   gli::save(Texture, "cube_rgba8_unorm.ktx");
   gli::save(Texture, "cube_rgba8_unorm.dds");
   ```

   `test/core/core_texture_cube.cpp:221-231` 的单立方体 loader 测试使用同一套 L0 六色（F0 红、F1 橙 `(255,128,0)`、F2 黄、F3 绿、F4 青、F5 蓝）。

### 3.3 随库数据文件的数值复核（可复核边界输入）

独立 Python 解析（`python3 -I`，只读）与 GLI 自身加载（验证程序 A 段）得到**完全一致**的面表。文件头关键字节（偏移为文件绝对偏移）：

**`data/cube_rgba8_unorm.dds`（196 字节）**

| 字段 | 文件偏移 | 实测值 | 含义 |
|---|---:|---|---|
| magic `DDS ` | `0x00` | `44 44 53 20` | `load_dds.inl:9,167` |
| Header.Size | `0x04` | `0x7c` = 124 | `static_assert(sizeof(dds_header)==124)`（`load_dds.inl:72`） |
| Flags | `0x08` | `0x0002100F` | CAPS\|HEIGHT\|WIDTH\|PIXELFORMAT\|MIPMAPCOUNT |
| Height / Width | `0x0c / 0x10` | `1 / 1` | 1×1 面 |
| Pitch | `0x14` | `0x20` = 32 | 旧归档写出的 pitch 字段；加载器不使用它，数据尺寸以头/格式计算 |
| PixelFormat.dwSize | `0x4c`（hdr+72，`dds_pixel_format` 起点） | `32` | `load_dds.inl:47-54` |
| PixelFormat.dwFlags | `0x50` | `0x4` | `DDPF_FOURCC`（`load_dds.inl:177`） |
| PixelFormat.dwFourCC | `0x54` | `0x30315844` = `'DX10'` | 触发 DX10 扩展头解析（`load_dds.inl:177-181`） |
| PixelFormat.dwRGBBitCount | `0x58` | `32` | 每纹素 32 位 |
| R/G/B/A mask | `0x5c / 0x60 / 0x64 / 0x68` | `0x00ff0000 / 0x0000ff00 / 0x000000ff / 0xff000000` | 标准 A8R8G8B8 位掩码；格式最终由 DX10 `DXGI_FORMAT=28` 判定为 RGBA8（`load_dds.inl:274-275`） |
| SurfaceFlags | `0x6c`（hdr+104） | `0x00401000` | `DDSCAPS_TEXTURE(0x1000)\|DDSCAPS_MIPMAP(0x400000)`（`load_dds.inl:40-45`） |
| CubemapFlags | `0x70`（hdr+108） | `0x0000FE00` | `ALLFACES(0xFC00)\|CUBEMAP(0x200)`，六脸全置 |
| Reserved2[3] | `0x74/0x78/0x7c` | `0` | — |
| DX10.Format | `0x80`（hdr+124，紧接 124 字节 DDS 头） | `28` | `DXGI_FORMAT_R8G8B8A8_UNORM` |
| DX10.ResourceDimension | `0x84` | `3` | `D3D10_RESOURCE_DIMENSION_TEXTURE2D` |
| DX10.MiscFlag | `0x88` | **`0x00000000`** | 未置 `TEXTURECUBE(0x4)`（旧版写出痕迹；加载仍由 CubemapFlags 判定为 cube） |
| DX10.ArraySize | `0x8c` | **`2`** | 2 个立方体数组层 |
| DX10.AlphaFlags | `0x90` | `0` | — |
| 像素载荷起点 | `0x94`（148） | 48 字节 = 2×6×1×4 | `196-148=48`，与 `Texture.size()==48` 吻合（A 段打印） |

以上偏移由 `python3 -I` 逐 u32 转储复核（关键序列：`0x4c: 20 00 00 00`（pf size=32）、`0x50: 04 00 00 00`（FOURCC）、`0x54: 44 58 31 30`（"DX10"）、`0x58: 20 00 00 00`（bpp=32）、`0x5c..0x68` 为四个掩码），与 GLI 的 C++ 结构布局（`static_assert(sizeof(dds_header)==124)`，`load_dds.inl:72`）及 GLI 实际加载结果三者一致。

**`data/cube_rgba8_unorm.ktx`（180 字节）**：12 字节 KTX10 magic（`load_ktx.inl:9`）；头字段从文件 `0x0c` 起：Endianness=`0x04030201`@`0x0c`、GLType=`0x1401`(UNSIGNED_BYTE)@`0x10`、GLFormat=`0x1908`(RGBA)@`0x18`、GLInternalFormat=`0x8058`(RGBA8)@`0x1c`、W=H=1@`0x24/0x28`、NumberOfArrayElements=**2**@`0x30`、NumberOfFaces=**6**@`0x34`、NumberOfMipmapLevels=1@`0x38`、BytesOfKeyValueData=0@`0x3c`；每级 imageSize=`0x30`=48@`0x40`；载荷 `0x44..0x73` 与 DDS **逐字节相同**；`0x74..0xb3` 为 64 字节零填充（GLI KTX 加载按声明尺寸只读 48 字节，`load_ktx.inl:89-93`）。

**GLI 实际加载结果（验证程序 A 段原文）**——两种文件都被 GLI 解码为 `TARGET_CUBE_ARRAY(8) layers=2 faces=6 levels=1 extent=(1,1,1) size=48`，且通过 `Texture.load<u8vec4>(coord(0,0,0), L, F, 0)` 与 `data<u8vec4>(L,F,0)` 指针偏移双重核对：

```
L0 F0 +X  RGBA=(255,  0,  0,255)  texelOffsetFromBase=0
L0 F1 -X  RGBA=(255,127,  0,255)  texelOffsetFromBase=1
L0 F2 +Y  RGBA=(255,255,  0,255)  texelOffsetFromBase=2
L0 F3 -Y  RGBA=(  0,255,  0,255)  texelOffsetFromBase=3
L0 F4 +Z  RGBA=(  0,255,255,255)  texelOffsetFromBase=4
L0 F5 -Z  RGBA=(  0,  0,255,255)  texelOffsetFromBase=5
L1 F0 +X  RGBA=(255,127,127,255)  texelOffsetFromBase=6
L1 F1 -X  RGBA=(255,191,127,255)  texelOffsetFromBase=7
L1 F2 +Y  RGBA=(255,255,127,255)  texelOffsetFromBase=8
L1 F3 -Y  RGBA=(127,255,127,255)  texelOffsetFromBase=9
L1 F4 +Z  RGBA=(127,255,255,255)  texelOffsetFromBase=10
L1 F5 -Z  RGBA=(127,127,255,255)  texelOffsetFromBase=11
```

这与 `core_texture_cube_array.cpp:209-227` 的调色板**逐通道一致**，证明：(a) GLI 槽位顺序就是测试作者约定的 `F0..F5 = +X..-Z`；(b) DDS 整块拷贝与 KTX 逐图像拷贝两条路径产生相同的面序；(c) `data/` 中文件是该测试图案的归档产物（且为 2 层 cube array，不是单 cube；DDS 的 DX10 `MiscFlag=0` 说明归档文件由更早版本写出，但当前加载器仍正确处理）。

---

## 4. 方向 → 面 → 坐标变换（逐面推导）

### 4.1 公式来源与 GLI 坐标约定

OpenGL 扩展规范 `GL_EXT_texture_cube_map`（[NVIDIA 镜像全文](https://developer.download.nvidia.com/opengl/specs/GL_EXT_texture_cube_map.txt)，本机下载于 `/tmp/cube_report/gl_cube_spec.txt`）第 642-657 行给出权威选择表与公式。原文表：

```
 major axis    target                             sc     tc    ma
 +rx           TEXTURE_CUBE_MAP_POSITIVE_X_EXT    -rz    -ry   rx
 -rx           TEXTURE_CUBE_MAP_NEGATIVE_X_EXT    +rz    -ry   rx
 +ry           TEXTURE_CUBE_MAP_POSITIVE_Y_EXT    +rx    +rz   ry
 -ry           TEXTURE_CUBE_MAP_NEGATIVE_Y_EXT    +rx    -rz   ry
 +rz           TEXTURE_CUBE_MAP_POSITIVE_Z_EXT    +rx    -ry   rz
 -rz           TEXTURE_CUBE_MAP_NEGATIVE_Z_EXT    -rx    -ry   rz

   s = ( sc/|ma| + 1 ) / 2
   t = ( tc/|ma| + 1 ) / 2
```

两个关键细节：

1. 分母是 **`|ma|`（绝对值）**，表中 `ma` 列对负轴行仍写轴变量本身（如 `-rx` 行 `ma=rx`）。对立方表面上的点（主分量固定为 ±1），`|ma|=1`。**用带符号分母是最常见的镜像错误**（第 6.1 节量化）。
2. GLI CPU 采样器把归一化坐标 `(u,v)` 直接映射到存储行列：最近点 `Texel = round(SampleCoord * (Extent-1))`（`gli/core/coord.hpp:21-30`，`TexelLast = Extent-1` 见 `:24`），而 `y` 即行号（`storage_linear.inl:119`）。因此在「面数据按 GL/规范朝向摆放、首字节行对应 `t=0`」的约定下，规范的 `(s,t)` 可直接作为 GLI 的 `(u,v)`，整数纹素坐标取 `(round(u*(N-1)), round(v*(N-1)))`。（非 border 最近滤波走 `filter_compute.hpp:83` 的 `extent_type(SampleCoordWrap*TexelLast + 0.5)` 截断，对本报告所有正坐标探针与 `round` 结果相同。）

### 4.2 逐面变换表（立方表面，主分量 = ±1）

设方向 `d=(x,y,z)` 已落在单位立方表面（被选主坐标轴分量为 ±1，其余两分量 ∈ [−1,1]），`u` 对应 GLI 列号方向、`v` 对应 GLI 行号方向（`v=0` = 首行）：

| F | 面 | 选择条件（最大绝对分量） | `u =` | `v =` | `u` 增大沿世界轴 | `v`（行号）增大沿世界轴 | 存储角 `(x=0,y=0)` 的立方角 |
|---:|---|---|---|---|---|---|---|
| 0 | **+X** | `\|x\|` 最大且 `x≥0` | `(1 − z)/2` | `(1 − y)/2` | **−Z** | **−Y** | `(+X,+Y,+Z)` |
| 1 | **−X** | `\|x\|` 最大且 `x<0` | `(1 + z)/2` | `(1 − y)/2` | **+Z** | **−Y** | `(−X,+Y,−Z)` |
| 2 | **+Y** | `\|y\|` 最大且 `y≥0` | `(1 + x)/2` | `(1 + z)/2` | **+X** | **+Z** | `(−X,+Y,−Z)` |
| 3 | **−Y** | `\|y\|` 最大且 `y<0` | `(1 + x)/2` | `(1 − z)/2` | **+X** | **−Z** | `(−X,−Y,+Z)` |
| 4 | **+Z** | `\|z\|` 最大且 `z≥0` | `(1 + x)/2` | `(1 − y)/2` | **+X** | **−Y** | `(−X,+Y,+Z)` |
| 5 | **−Z** | `\|z\|` 最大且 `z<0` | `(1 − x)/2` | `(1 − y)/2` | **−X** | **−Y** | `(+X,+Y,−Z)` |

「u+/v+ 轴」与「(0,0) 角」两列由验证程序 B 段用逆映射逐面计算打印（`verify_output.txt:42-48`），与上表手推一致。六个面中心方向 `±X/±Y/±Z` 都映射到 `u=v=0.5`，N=8 时纹素 `(4,4)`（B 段 `:35-40`）——即每面中心都是几何中心纹素，这是任何正确映射都应满足的自检点。

### 4.3 每面四角与立方体 8 顶点的归属（边界坐标）

N=8 时角点纹素坐标为 `0` 或 `7`（`round(0*7)=0`、`round(1*7)=7`）。下表给出每个存储角 `(x,y)` 对应的世界立方顶点 `(sx,sy,sz)`（每个立方顶点恰好出现在 3 个面上）：

| Face | `(0,0)` 首行首列 | `(7,0)` 首行末列 | `(0,7)` 末行首列 | `(7,7)` 末行末列 |
|---|---|---|---|---|
| F0 +X | `(+1,+1,+1)` | `(+1,+1,−1)` | `(+1,−1,+1)` | `(+1,−1,−1)` |
| F1 −X | `(−1,+1,−1)` | `(−1,+1,+1)` | `(−1,−1,−1)` | `(−1,−1,+1)` |
| F2 +Y | `(−1,+1,−1)` | `(+1,+1,−1)` | `(−1,+1,+1)` | `(+1,+1,+1)` |
| F3 −Y | `(−1,−1,+1)` | `(+1,−1,+1)` | `(−1,−1,−1)` | `(+1,−1,−1)` |
| F4 +Z | `(−1,+1,+1)` | `(+1,+1,+1)` | `(−1,−1,+1)` | `(+1,−1,+1)` |
| F5 −Z | `(+1,+1,−1)` | `(−1,+1,−1)` | `(+1,−1,−1)` | `(−1,−1,−1)` |

复核例（可手工代入 4.2 公式）：立方顶点 `(+1,+1,+1)` 在 F0 得 `u=(1−1)/2=0, v=(1−1)/2=0` → `(0,0)`；在 F2 得 `u=(1+1)/2=1, v=(1+1)/2=1` → `(7,7)`；在 F4 得 `u=1, v=0` → `(7,0)`。与上表及 C 段端点输出（`verify_output.txt:57,89,65`）三处一致。

### 4.4 左右手系与行原点

- 上表的世界轴采用**右手系**约定（`+X` 向右、`+Y` 向上、`+Z` 朝向观察者；OpenGL 立方体表本身是 API 无关的方向→面映射，但其 `sc/tc` 符号定义了每张面图像在该坐标系下的摆放）。GLI 存储层**不感知坐标系**：它只保证槽序与行主序，`y=0` 即数据首行，不做「上/下」语义解释。
- OpenGL 像素上传惯例中内存首行对应 `t=0`（与 GLI `v=0→y=0` 同向），所以「GLI 行序 + 4.2 表」构成自洽的 GL 风格采样链；GLI 自带的 `gli::flip`（第 6.3 节）正是用于在行原点约定不同的图像数据之间反转行序的通用工具，但它对立方体只做统一的 v 镜像。
- DDS 容器的立方体定义源自 Direct3D（左手系传统 + D3D 自己的面朝向图示，见 [D3D9 Cubic Environment Mapping](https://learn.microsoft.com/en-us/windows/win32/direct3d9/cubic-environment-mapping)：*"Each face of the cube is oriented perpendicular to the x/y, y/z, or x/z plane, in world space … The orientation of the faces is shown in the following illustration"*）。**面的存储顺序两边相同（3.1），但面内轴符号约定在部分面上可能不同**；GLI 的 DDS 路径对此零转换（`load_dds.inl:298`）。这是第 6.4 节镜像风险的根源。

---

## 5. 相邻面拼接关系（12 条边全表）

### 5.1 拼接关系总表（由 4.2 公式逐边推导，程序 C 段复算）

下表中「边中点 cell」取 N=8、变化轴参数 `p=0` 时两侧的整数纹素坐标（完整 `p=−1,0,+1` 三点输出见 `verify_output.txt:54-101`）。「坐标关系」是同一世界边上两侧归一化坐标的等式。

| # | 共享边（世界轴） | 面 A 侧边 | 面 B 侧边 | 沿边参数关系 | N=8 中点 cell：A → B |
|---:|---|---|---|---|---|
| 1 | `+X/+Y`（`x=+1,y=+1`，变 z=p） | F0 `v=0` 行（y=0） | F2 `u=1` 列（x=7） | `u_F0 + v_F2 = 1`（**反转**） | `(4,0)` → `(7,4)` |
| 2 | `+X/−Y`（`x=+1,y=−1`，变 z=p） | F0 `v=1` 行（y=7） | F3 `u=1` 列（x=7） | `u_F0 = v_F3`（恒等） | `(4,7)` → `(7,4)` |
| 3 | `+X/+Z`（`x=+1,z=+1`，变 y=p） | F0 `u=0` 列（x=0） | F4 `u=1` 列（x=7） | `v_F0 = v_F4 = (1−p)/2`（恒等） | `(0,4)` → `(7,4)` |
| 4 | `+X/−Z`（`x=+1,z=−1`，变 y=p） | F0 `u=1` 列（x=7） | F5 `u=0` 列（x=0） | `v_F0 = v_F5 = (1−p)/2`（恒等） | `(7,4)` → `(0,4)` |
| 5 | `−X/+Y`（`x=−1,y=+1`，变 z=p） | F1 `v=0` 行（y=0） | F2 `u=0` 列（x=0） | `u_F1 = v_F2 = (1+p)/2`（恒等） | `(4,0)` → `(0,4)` |
| 6 | `−X/−Y`（`x=−1,y=−1`，变 z=p） | F1 `v=1` 行（y=7） | F3 `u=0` 列（x=0） | `u_F1 + v_F3 = 1`（**反转**） | `(4,7)` → `(0,4)` |
| 7 | `−X/+Z`（`x=−1,z=+1`，变 y=p） | F1 `u=1` 列（x=7） | F4 `u=0` 列（x=0） | `v_F1 = v_F4 = (1−p)/2`（恒等） | `(7,4)` → `(0,4)` |
| 8 | `−X/−Z`（`x=−1,z=−1`，变 y=p） | F1 `u=0` 列（x=0） | F5 `u=1` 列（x=7） | `v_F1 = v_F5 = (1−p)/2`（恒等） | `(0,4)` → `(7,4)` |
| 9 | `+Y/+Z`（`y=+1,z=+1`，变 x=p） | F2 `v=1` 行（y=7） | F4 `v=0` 行（y=0） | `u_F2 = u_F4 = (1+p)/2`（恒等） | `(4,7)` → `(4,0)` |
| 10 | `+Y/−Z`（`y=+1,z=−1`，变 x=p） | F2 `v=0` 行（y=0） | F5 `v=0` 行（y=0） | `u_F2 + u_F5 = 1`（**反转**） | `(4,0)` → `(4,0)` |
| 11 | `−Y/+Z`（`y=−1,z=+1`，变 x=p） | F3 `v=0` 行（y=0） | F4 `v=1` 行（y=7） | `u_F3 = u_F4 = (1+p)/2`（恒等） | `(4,0)` → `(4,7)` |
| 12 | `−Y/−Z`（`y=−1,z=−1`，变 x=p） | F3 `v=1` 行（y=7） | F5 `v=1` 行（y=7） | `u_F3 + u_F5 = 1`（**反转**） | `(4,7)` → `(4,7)` |

读法示例（边 1，`+X/+Y`）：同一方向 `d=(1,1,p)`，在 F0 上 `u0=(1−p)/2、v0=0`（落在 F0 首行），在 F2 上 `u2=1、v2=(1+p)/2`（落在 F2 末列）；`p=+1`（顶点 `+++`）时 F0 `(0,0)`、F2 `(7,7)`；`p=−1`（顶点 `++−`）时 F0 `(7,0)`、F2 `(7,0)`——注意两端点在两侧的坐标走向相反，这就是拼接时必须处理的**沿边方向反转**。

### 5.2 跨面方向变化专例：`+Z → +X` 扫掠（要求的「至少一个跨面方向变化」）

取方向扫掠 `d(q)=(q, 0.2, 1)`（`y=0.2` 固定），让 `q` 从 `0.6` 增至 `1.4`。主分量选择在 `q=1` 处发生**面状态转移**：`q<1` 时 `|z|=1` 主导 → **F4(+Z)**；`q>1` 时 `|x|=q` 主导 → **F0(+X)**；`q=1` 恰好落在共享边 `+X/+Z`（规范允许实现自定义平局规则，这里按表中 `+x` 行优先解析到 F0，同时对两面临界值分别计算）。

验证程序 D 段输出（N=8 cell 为 `round(u*7),round(v*7)`）：

| q | 选中面 | u | v | N=8 cell |
|---:|---|---:|---:|---|
| 0.60 | F4 +Z | 0.8000 | 0.4000 | `(6,3)` |
| 0.80 | F4 +Z | 0.9000 | 0.4000 | `(6,3)` |
| 0.95 | F4 +Z | 0.9750 | 0.4000 | `(7,3)`（逼近 F4 右列） |
| **1.00（边界）** | F0 +X（平局解析） | 0.0000 | 0.4000 | `(0,3)`（F0 左列） |
| 1.05 | F0 +X | 0.0238 | 0.4048 | `(0,3)` |
| 1.20 | F0 +X | 0.0833 | 0.4167 | `(1,3)` |
| 1.40 | F0 +X | 0.1429 | 0.4286 | `(1,3)` |

**边界状态转移的两侧同时计算**（`q=1, y=0.2`，即 `d=(1,0.2,1)`）：

```
F4(+Z): u = (1+x)/2 = 1.0000（右边界 u=1）  v = (1-y)/2 = 0.4000 → cell (7,3)
F0(+X): u = (1-z)/2 = 0.0000（左边界 u=0）  v = (1-y)/2 = 0.4000 → cell (0,3)
=> v_F0 == v_F4 == (1-y)/2 = 0.4000，跨面时行坐标连续、无反转（对应总表边 3）。
```

更对称的边中点输入 `d=(1,0,1)`（`y=0`）：`v=0.5 → round(3.5)=4`，两侧落点为 **F4 `(7,4)` 与 F0 `(0,4)`**（D 段 `:118`）。这两个纹素经 GLI 实际存储 `store/load` 往返核验（E 段）：

```
orig F4 +Z cell(x=7,y=4) -> RGBA=(160,224,128,255)   # 编码 R=F*40=160, G=x*32=224, B=y*32=128
orig F0 +X cell(x=0,y=4) -> RGBA=(  0,  0,128,255)
```

即「同一跨面方向 → 两个面的边界纹素坐标」这条链完全可用 GLI 的真实 `texture_cube` 读写复算。

### 5.3 拼接规律小结

- 12 条边中，**8 条**在两侧的共享参数以**同一符号**映射到各自的 `u` 或 `v`（恒等关系），**4 条**存在坐标互补反转（边 1、6、10、12）。
- 每条边的两个端点在两侧的纹素走向要么同向、要么反向；正确的立方体美术/采样必须让**边界纹素序列按 5.1 的关系对齐**（含反转）。GLI 不提供这层对齐或跨边滤波（第 6.2 节）。

---

## 6. 当前实现中会造成接缝或镜像的具体条件

以下每条都给出「触发条件 → 源码机制 → 可复算证据/观测」。

### 6.1 C1：方向映射表符号错误，负轴面被送到对边（镜像）

**机制**：GLI 不做方向映射（`sampler_cube.hpp:45` 的 `texture_lod` 只收 `SampleCoord2D + Face`；全库无 `dir_to_face`）。若调用方自行实现的表把规范公式的 `|ma|` 写成带符号主分量（或直接套用另一套约定的符号），错误只在 **F1/F3/F5 三个负轴面**爆发（正轴面 F0/F2/F4 的 `ma>0`，两种写法相同——G 段控制探针证实 F0 结果不变）。

**可复算输入与输出**（验证程序 G 段，N=8）：

| 方向探针 | 面 | 规范表落点（正确边） | 带符号分母错误表落点（实际几何边） |
|---|---|---|---|
| `d=(−1,0,+1)`（`−X/+Z` 中点） | F1 | `uv=(1,0.5)` → **`(7,4)`**（边 `−X/+Z`，邻 F4 `(0,4)`） | `uv=(0,0.5)` → **`(0,4)`**，逆映射回方向 `(−1,0,−1)` = 边 **`−X/−Z`** |
| `d=(0,−1,+1)`（`−Y/+Z` 中点） | F3 | `uv=(0.5,0)` → **`(4,0)`**（边 `−Y/+Z`，邻 F4 `(4,7)`） | `uv=(0.5,1)` → **`(4,7)`** = 边 **`−Y/−Z`** |
| `d=(+1,0,−1)`（`+X/−Z` 中点） | F5 | `uv=(0,0.5)` → **`(0,4)`**（边 `+X/−Z`，邻 F0 `(7,4)`） | `uv=(1,0.5)` → **`(7,4)`**，逆映射 `(−1,0,−1)` = 边 **`−X/−Z`** |
| `d=(+1,0,+1)`（F0 对照） | F0 | `(0,4)` | `(0,4)`（无差异） |

**后果**：跨面采样时，某方向本应取 A 边，错误表却在同一面的**对侧边缘**取纹素（或取到与真正邻面不衔接的边），表现为特定三个面上的**镜像/错位接缝**；含文字、箭头、方向性渐变的内容最易目视确认。复算命令即 1.2 的 `cube_verify` G 段。

> 同类风险还包括：把 D3D/DDS 风格面内符号表用于 GLI/GL 顺序的槽位、或把归一化 `[0,1]` 与 GLI 的 `round(u*(N-1))` 网格约定混用（例如额外做半纹素偏移），都会在边界产生 1 纹素错位。

### 6.2 C2：采样与 mipmap 均为单面内操作，无跨边混合（接缝被放大）

**源码机制**：

```cpp
// gli/core/sampler_cube.inl:53-62
normalized_type const SampleCoordWrap(this->Wrap(SampleCoord.x), this->Wrap(SampleCoord.y));
return this->Filter(this->Texture, this->Convert.Fetch, SampleCoordWrap,
                   size_type(0), Face, Level, this->BorderColor);
```

`Filter` 的类型是 `filterBase<detail::DIMENSION_2D, texture_type, …>`（`gli/sampler_cube.hpp:57`），Fetch 调用把 `Face` 原样透传（`sampler_cube.inl:31`：`Convert.Fetch(this->Texture, TexelCoord, 0, Face, Level)`）。2D linear 特化只取同一 `Face` 的 4 个邻接纹素（`filter_compute.hpp:188-200`），nearest 特化同样只访问本面（`filter_compute.hpp:80-87`）。mipmap 生成按面循环、每面独立做 2D 降采样：

```cpp
// gli/core/sampler_cube.inl:80-81
detail::generate_mipmaps_2d<…>(this->Texture, this->Convert.Fetch, this->Convert.Write,
    0, 0, BaseFace, MaxFace, BaseLevel, MaxLevel, Minification);
```

高层封装 `gli::generate_mipmaps(texture_cube…)` 也是构造 `fsamplerCube(Texture, WRAP_CLAMP_TO_EDGE)` 后逐面生成（`gli/core/generate_mipmaps.inl:63-72`）。

**后果与条件**：

- 线性过滤在 `u→1` 时最多混合本面 `x=N-2/N-1` 两列（`make_coord_linear`，`coord.hpp:48-65`；`u=1` 时 `ScaledCoord=N-1`、Floor=Ceil=N-1、Blend=0），**永远不会读到相邻面的边缘纹素**。标准 GPU 立方采样（`GL_TEXTURE_CUBE_MAP` + 硬件跨边）或专用 cube 过滤会做边纹素/跨面加权，GLI CPU 采样器没有对应物。
- 因此只要美术/转换链在 5.1 的拼接关系上存在哪怕 1 纹素的朝向或数值偏差（C1/C3/C4 的任一），边界处就没有跨面插值来掩盖，表现为**硬接缝**；mipmap 级中每面边缘各自平均，相邻面边缘的 mip 纹素不共享，**低 mip 级接缝/色差更明显**。
- 触发条件：用 `sampler_cube` 的 `FILTER_LINEAR` 对非理想拼接的立方体做 LOD 采样，或调用 `gli::generate_mipmaps` 后在小尺寸下观察边。

### 6.3 C3：`gli::flip(texture_cube)` 是「逐面统一垂直翻转」，会破坏 8/12 边拼接（镜像）

**源码机制**：底层 `detail::flip` 按行倒序拷贝（`gli/core/flip.inl:6-20`）：

```cpp
for (int y = 0; y < ImageDst.extent().y; ++y) {
    size_t OffsetDst = LineSize * y;
    size_t OffsetSrc = ImageSrc.size() - (LineSize * (y + 1));   // 第 y 行 ← 源第 H-1-y 行
    memcpy(ImageDst.data<byte>() + OffsetDst, ImageSrc.data<byte>() + OffsetSrc, LineSize);
}
```

立方体特化对 `Face=0..5`、`Level=0..` **逐个**调用同一行翻转，没有面间重排、没有逐面旋转/镜像参数（`flip.inl:227-248`）：

```cpp
for (texture_cube::size_type Face = 0; Face < Flip.faces(); ++Face)
for (texture_cube::size_type Level = 0; Level < Flip.levels(); ++Level)
    detail::flip(Flip[Face][Level], Texture[Face][Level], BlockSize);
```

验证程序 E 段用 8×8 编码立方体（`R=F*40, G=x*32, B=y*32`）对全部 `6×8×8=384` 纹素断言：

```
Flip[F](x,y) == Orig[F](x,7-y) for all 6*8*8 texels: TRUE
flip F0 (0,0) -> (0,0,224,255) == orig F0 (0,7) -> (0,0,224,255)
flip F4 (7,4) -> (160,224, 96,255) == orig F4 (7,3) -> (160,224, 96,255)
```

**对拼接的影响（F 段边中点内容审计）**：翻转后在规范坐标 `(u,v)` 采样，读到的是原立方体在 `(u, 1−v)` 的内容。对 12 条边中点逐条审计翻转后两侧内容所属的立方体边：

```
Edge +X/+Y : F0 flip-content edge=+X/-Y  | F2 flip-content edge=+X/+Y | *** MISMATCH ***
Edge +X/-Y : F0 flip-content edge=+X/+Y  | F3 flip-content edge=+X/-Y | *** MISMATCH ***
Edge +X/+Z : F0 ...=+X/+Z | F4 ...=+X/+Z | STITCH-KEPT（两侧一起镜像）
Edge +X/-Z : F0 ...=+X/-Z | F5 ...=+X/-Z | STITCH-KEPT
Edge -X/+Y : F1 ...=-X/-Y | F2 ...=-X/+Y | *** MISMATCH ***
Edge -X/-Y : F1 ...=-X/+Y | F3 ...=-X/-Y | *** MISMATCH ***
Edge -X/+Z : F1 ...=-X/+Z | F4 ...=-X/+Z | STITCH-KEPT
Edge -X/-Z : F1 ...=-X/-Z | F5 ...=-X/-Z | STITCH-KEPT
Edge +Y/+Z : F2 ...=+Y/-Z | F4 ...=-Y/+Z | *** MISMATCH ***
Edge +Y/-Z : F2 ...=+Y/+Z | F5 ...=-Y/-Z | *** MISMATCH ***
Edge -Y/+Z : F3 ...=-Y/-Z | F4 ...=+Y/+Z | *** MISMATCH ***
Edge -Y/-Z : F3 ...=-Y/+Z | F5 ...=+Y/-Z | *** MISMATCH ***
=> 统一垂直翻转破坏 8/12 条边的中点对应；其余 4 条（四个 X↔Z 边）两侧虽仍配对，
   但沿边参数方向被同时反转（等价于该边被镜像）。
```

**具体触发条件**：

1. 对一个**已按第 4 节规范表摆放**的 `texture_cube`（例如用方向相干程序生成、或加载自 GL/KTX 约定的立方体）调用 `gli::flip()`——该操作的语义是「每张 2D 图上下颠倒」，而立方体六个面的 `v` 轴对应不同世界轴（4.2 表 `v+` 列有 −Y/+Z/−Z 等不同方向），统一翻转不是合法的立方体朝向转换；
2. 把按「顶向下图像行序」准备的六个面直接装入槽位后，期望用 4.2 表采样，却只用一次 `gli::flip(cube)` 做全局行翻转（正确做法需要按面做不同的旋转/反射组合或面置换）；
3. 对压缩格式（S3TC）调用 flip：`flip_s3tc` 同样是逐面、按块行倒序（`flip.inl:22-171,242-245`），结论相同。

测试缺口使该问题不会被 CI 拦截：`test/core/core_flip.cpp` 的 `test_texture` 只实例化 `texture2d` 与 `texture2d_array`（`core_flip.cpp:31-60`），且断言仅为 `flip(flip(T))==T`（对合性），不验证任何立方体边拼接。

### 6.4 C4：DDS 加载零朝向转换 + 标志计数/顺序假设 + 容器约定差（镜像/接缝的文件级条件）

**源码机制与具体条件**：

1. **零拷贝、零归一化**：`load_dds` 对立方体只解析标志/格式，随后 `memcpy` 整个载荷（`load_dds.inl:298`），不读取也不修正任何面内方向；`load_ktx` 同样只按字节拷贝（`load_ktx.inl:91`）。因此 GLI 内存中 `Face F` 的图像朝向**完全继承文件写入方**。
2. **面数按标志位 `popcount`，不建立标志→槽位映射**（`load_dds.inl:281-282`）。对标准全脸文件（六标志齐全、物理顺序即 `+X..−Z`）恰好正确（3.3 已用数据文件证明）。但在以下输入下会出现槽位语义问题：
   - **部分面 DDS**（如只含 `+X,−Y,+Z` 三脸，微软文档允许 *"with any missing faces omitted"*）：`FaceCount=3`，GLI 按物理流顺序填入槽 `0,1,2`，而这三个槽在 GLI/标准约定里代表 `+X,−X,+Y`——**标志位身份被丢弃**，后续按 3.1 主表解释必然错面（错误面 + 错误拼接 → 接缝/镜像）。当前 `texture_cube` 构造硬编码 6 面（`texture_cube.inl:7,11`），但 `load_dds` 返回的是通用 `gli::texture`（`load_dds.inl:290`），其 `faces()` 可以是 popcount 结果，调用方若用 `texture_cube(Texture)` 视图包装（`texture_cube.inl:14-16` 仅改 target 不校验面数）就会进入不一致状态。
   - **DX10 立方体数组**：目标判定先看 CubemapFlags 再用 `Header10.ArraySize>1` 区分 `TARGET_CUBE_ARRAY`（`load_dds.inl:122-128`）；DX10 数组布局是「每 6 张一面组」的 2D 数组（微软文档：*"arrays of cubemaps … 2D texture arrays with a multiple of 6 images (6, 12, 18, …)"*），GLI 的 Layer→Face 布局与之同构（2.2），随库文件即此情形（ArraySize=2），无问题；但若文件 `MiscFlag` 与 caps2 矛盾或 ArraySize 非 6 倍数，仍按线性布局解释。
3. **D3D(DDS) 与 GL(KTX) 面内朝向约定差**：两种容器的**面顺序相同**（3.1），但 DDS 立方体的面图像朝向遵循 D3D 立方体映射/图示，KTX 遵循 OpenGL 约定。GLI 在 `load_dds`↔`load_ktx`/`save_*` 之间不做任何逐面轴变换；`core_load_dds.cpp`/`core_load_ktx.cpp` 的测试只比较「保存→加载」字节/格式往返（`test/core/core_load_dds.cpp:42`、`core_load_ktx.cpp:26`），**不与任何方向基准比对**。于是：
   - 把 D3D 工具导出的 DDS 立方体直接用第 4 节 GL 表（或上传为 `GL_TEXTURE_CUBE_MAP` 不经修正）采样，部分面会镜像、边对接反转——数值机制与 C1/G 段同类（符号表差异落在负轴面与 Y 面）；
   - 反过来，把 GLI 按 GL 约定生成的立方体 `save_dds`（无条件声明 `ALLFACES`，`save_dds.inl:105`）交给 D3D 管线按 D3D 朝向解释，也会得到镜像。
4. **写出端的「声明即规范」**：`save_dds` 只要 `faces()>1` 就 `GLI_ASSERT(faces()==6)` 并写全脸标志（`save_dds.inl:102-105`），但不验证六个面内容是否符合该顺序/朝向。调用方若按自己的（可能不同的）面序填充 `texture_cube`，保存出的 DDS 在元数据上声称标准顺序，下游无法察觉内容错位。

### 6.5 C5：wrap 不跨面，边界钳制只取本面边缘

`sampler` 的 wrap 函数表把 `WRAP_CLAMP_TO_EDGE → glm::clamp`、`WRAP_REPEAT → glm::repeat`、`WRAP_MIRROR_REPEAT → glm::mirrorRepeat` 等（`gli/core/sampler.inl:20-34`；枚举见 `gli/sampler.hpp:11-19`，函数指针类型 `float(*)(float const&)` 见 `sampler.hpp:40`）。但 `sampler_cube::texture_lod` 只对**两个 2D 坐标分量**应用 wrap（`sampler_cube.inl:59`），`Face` 是独立整数参数、不参与 wrap。因此：

- 不存在「u 超出 [0,1] 后绕到相邻面」的语义；`WRAP_REPEAT` 只会在**同一面**上重复。
- `WRAP_CLAMP_TO_EDGE` 下边界采样等价于取本面边缘纹素（C2 的坐标分析），与相邻面边缘是否几何对齐完全无关——对齐责任在数据/映射链。

### 6.6 C6：测试与数据未守护朝向（回归缺口）

- `test/core/core_texture_cube.cpp` 的立方体测试覆盖分配、`operator[]` 指针别名（`:102-138`）、`load/store` 各格式（`:250-595`）与 DDS 往返（`:214-244`），图案均为**整面纯色**或单纹素样本；任何面内旋转/翻转/镜像都不会被这些断言发现（字节往返只证明 GLI 自洽）。
- 随库 `data/cube_rgba8_unorm.dds/.ktx` 为 **1×1**（3.3），只能证明面顺序/容器解析，不能证明面内轴向。
- `test/core/core_flip.cpp` 无 cube 用例（见 C3）。
- 一处明显的调色板复制粘贴：`core_texture_cube.cpp:80-87` 中 `Colors[5] = glm::u8vec4(255, 255, 0, 255)`（黄）与 `Colors[2]` 完全相同，而同一文件 `loader::test` 的 L0 第 5 面是蓝色 `(0,0,255)`（`:227`），`core_texture_cube_array.cpp:217` 的 F5 也是蓝色。说明面索引的「轴语义」在测试数据里并未被严格当作朝向契约使用。

---

## 7. 使用与修复建议（供后续改动参考）

1. **方向采样应显式化**：在 GLI 上层（或用户代码）提供 `vec3 direction → (Face, u, v)` 的单一实现，严格采用 4.2 表与 `|ma|` 分母；建议附带本报告第 5 节的 12 边不变量自检（对每条边断言两侧边界 cell 的坐标关系）。
2. **跨面过滤**：若要在 CPU 采样器中消除接缝，需在边界（尤其 linear/mip 降采样）引入邻面边缘纹素（按 5.1 的反转关系取对应边），或在 mipmap 生成前做立方体边缘扩展（edge dilation）/跨面 box filter；当前逐面 `generate_mipmaps_2d` 不具备此能力。
3. **立方体翻转/旋转应按面定向**：为 `texture_cube` 增加 `flip` 的立方体感知版本——按 4.2 轴表对 F0..F5 分别选择恒等/水平/垂直翻转或 90° 旋转（或提供 `rotate_face`/`permute_faces`），而不是复用统一的 `detail::flip`。
4. **加载期朝向归一化可选化**：DDS 加载可识别 caps2 面身份（建立标志位→槽位映射而非仅 `popcount`），并对 D3D 约定提供「转换为 GL/GLI 朝向」的选项；至少应在文档中明确「GLI 不做立方体朝向转换，面内方向由文件约定决定」。
5. **补测试**：增加 N≥8 的方向相干图案（用 4.2 逆映射编码世界方向），断言 12 边边界纹素一致；增加 `flip(cube)` 的边拼接回归；为部分面 DDS 与 DDS/KTX 朝向差异加夹具。

---

## 附录 A：可复算的最小参考实现（与验证程序同源）

```cpp
#include <cmath>
#include <array>
// 与 GL_EXT_texture_cube_map 规范表（报告 4.2）逐行对应；
// f = GLI Face 索引 0..5（+X,-X,+Y,-Y,+Z,-Z）。
struct UV { double u, v; };
UV face_uv(int f, double x, double y, double z) {
    double sc, tc, ma;
    switch (f) {
      case 0: sc=-z; tc=-y; ma= x; break;   // +X
      case 1: sc= z; tc=-y; ma= x; break;   // -X  （公式用 |ma|）
      case 2: sc= x; tc= z; ma= y; break;   // +Y
      case 3: sc= x; tc=-z; ma= y; break;   // -Y
      case 4: sc= x; tc=-y; ma= z; break;   // +Z
      default:sc=-x; tc=-y; ma= z; break;   // -Z
    }
    double m = std::fabs(ma);
    return { (sc/m + 1.0)/2.0, (tc/m + 1.0)/2.0 };
}
// GLI coord.hpp:27 的最近纹素映射（N=边长）：
int texel_index(double uv, int N) { return (int)std::round(uv*(N-1)); }

// 逆映射：GLI 存储格 (u,v)（u=x/(N-1), v=y/(N-1)）→ 立方表面方向（用于构造
// 方向相干测试立方体与翻转审计）。
std::array<double,3> uv_to_dir(int f, double u, double v) {
    double a = 2*u-1, b = 2*v-1;
    switch (f) {
      case 0: return {  1, -b, -a };
      case 1: return { -1, -b,  a };
      case 2: return {  a,  1,  b };
      case 3: return {  a, -1, -b };
      case 4: return {  a, -b,  1 };
      default:return { -a, -b, -1 };
    }
}
```

复算边界例（`N=8`）：

```cpp
UV e = face_uv(4, 1,0,1);                 // d=(1,0,1) 在 +Z 面
// e.u=1.0, e.v=0.5 -> texel (7, round(3.5)=4)
UV g = face_uv(0, 1,0,1);                 // 同一方向在 +X 面
// g.u=0.0, g.v=0.5 -> texel (0,4)
UV w = face_uv_wrong_signed(1,-1,0,1);    // 见 6.1 的错误分母写法
// w.u=0.0, w.v=0.5 -> (0,4)，而正确 face_uv(1,-1,0,1) = (1.0,0.5) -> (7,4)
```

完整 12 边枚举、GLI 加载探测与 flip 全量断言见 `/tmp/cube_report/cube_verify.cpp`（输出 `verify_output.txt`）；DDS/KTX 头部解析见 `/tmp/cube_report/parse_cube_data.py`。

## 附录 B：关键源码位置索引

| 主题 | 位置 |
|---|---|
| 版本号 | `CMakeLists.txt:5` |
| 6 面构造（硬编码 6） | `gli/core/texture_cube.inl:6-12` |
| `Face` 视图/load/store | `gli/core/texture_cube.inl:48-74`；`gli/texture_cube.hpp:52-64` |
| 目标枚举（CUBE=7/CUBE_ARRAY=8） | `gli/target.hpp:9-20` |
| GL 目标枚举（CUBE=0x8513） | `gli/gl.hpp:299-310`；翻译表 `gli/core/gl.inl:307-321` |
| 线性偏移公式 | `gli/core/storage_linear.inl:27,95-108,116-120` |
| DDS 面标志枚举/ALLFACES | `gli/core/load_dds.inl:11-26` |
| DDS 目标判定/面数/拷贝 | `gli/core/load_dds.inl:120-142,280-298` |
| DDS 写出全脸标志/原样拷贝 | `gli/core/save_dds.inl:99-124` |
| KTX 头/目标/面循环拷贝 | `gli/core/load_ktx.inl:12-51,82-98` |
| KTX 写出面数/循环 | `gli/core/save_ktx.inl:56-87` |
| 单面 cube 采样入口 | `gli/core/sampler_cube.inl:26-32,52-62`；`gli/sampler_cube.hpp:45,57` |
| 坐标→纹素 | `gli/core/coord.hpp:21-65` |
| 滤波边界取纹素 | `gli/core/filter_compute.hpp:80-87,147-201,357-387` |
| wrap 函数表 | `gli/core/sampler.inl:14-34`；`gli/sampler.hpp:11-19,40` |
| mipmap 逐面生成 | `gli/core/sampler_cube.inl:64-82`；`gli/core/generate_mipmaps.inl:63-72` |
| flip 行反转/cube 特化 | `gli/core/flip.inl:6-20,227-248` |
| cube 测试调色板与数据来源 | `test/core/core_texture_cube_array.cpp:203-247` |
| 单 cube 调色板/往返 | `test/core/core_texture_cube.cpp:80-99,212-248` |
| flip 测试（无 cube 用例） | `test/core/core_flip.cpp:17-60` |
| 加载测试（仅往返） | `test/core/core_load_dds.cpp:29-47`；`test/core/core_load_ktx.cpp:16-30` |

## 外部规范来源

- OpenGL `GL_EXT_texture_cube_map` 方向选择表与 `s=(sc/|ma|+1)/2` 公式：<https://developer.download.nvidia.com/opengl/specs/GL_EXT_texture_cube_map.txt>（第 642-657 行，已下载复核）。
- Microsoft Learn, *DDS File Layout for Cubic Environment Maps*（六面物理顺序 `+X,-X,+Y,-Y,+Z,-Z`、每面主图+mip 连续、DX10 cube array = 6 的倍数 2D 数组）：<https://learn.microsoft.com/en-us/windows/win32/direct3ddds/dds-file-layout-for-cubic-environment-maps>
- Microsoft Learn, *Cubic Environment Mapping (Direct3D 9)*（立方体六面与 3D 方向向量、面朝向图示）：<https://learn.microsoft.com/en-us/windows/win32/direct3d9/cubic-environment-mapping>

---

*本报告所有 GLI 行为结论均可在上述 `文件:行号` 处核对；所有数值坐标均可由附录 A 代码与第 1.2 节命令重新计算。*
