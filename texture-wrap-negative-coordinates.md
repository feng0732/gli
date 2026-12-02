# 纹理采样器：负坐标与 wrap 模式源码诊断报告

> 目标仓库：`gli`（OpenGL Image），分支 `task/323`
> 诊断对象：`gli::sampler` 的 wrap 调度 + `GLM` 的 wrap 实现 + 坐标→纹素映射
> 结论一句话：**repeat 的负坐标处理（floor 取模）基本正确；mirror-clamp 两个模式因为复用了 `glm::mirrorClamp = fract(|s|)` 而在 |s|>1 时退化为"单向 mirror-repeat"，并且 `WRAP_MIRROR_CLAMP_TO_BORDER` 的边界色路径永远触发不了；此外非 border 的线性过滤在边界附近存在坐标量化缺陷。**

本报告所有数值都由仓库自带的 GLM（`external/glm`，版本 0.9.9.9）实测得到，复现程序见第 9 节。

---

## 1. 调用链与关键文件

采样一次（以 2D 为例）的实际路径：

```
sampler2d::texture_lod(SampleCoord, Level)          gli/core/sampler2d.inl:54-62
  └─ this->Wrap(SampleCoord.x / .y)                 gli/core/sampler2d.inl:60      // 每个分量独立 wrap
  └─ this->Filter(... SampleCoordWrap ...)          gli/core/sampler2d.inl:61
       └─ filter 由 get_filter(Mip, Min, is_border(Wrap)) 选出
                                                    gli/core/sampler2d.inl:14
                                                    gli/core/filter_compute.hpp:356-387
       └─ nearest / linear 把 wrap 后的 [0,1] 坐标映射为纹素索引
                                                    gli/core/filter_compute.hpp:47-292
                                                    gli/core/coord.hpp:47-85
```

- wrap 函数指针表：`gli/core/sampler.inl:20-34`
- wrap 枚举（表下标即枚举值）：`gli/sampler.hpp:11-19`
- 是否需要边界色：`gli/sampler.hpp:27-30`（仅 `CLAMP_TO_BORDER` 与 `MIRROR_CLAMP_TO_BORDER`）
- 1D/3D/cube/array 的 wrap 调用与 2D 完全同构，均在各自 `core/*.inl:59`（例如 `sampler1d.inl:59`、`sampler3d.inl:59`、`sampler_cube.inl:59`、`sampler1d_array.inl:59`、`sampler2d_array.inl:59`），因此下述结论对所有维度一致。

### 1.1 wrap 分派表（源码原文）

`gli/core/sampler.inl:22-30`

```cpp
static wrap_type Table[] =
{
    glm::clamp,              // WRAP_CLAMP_TO_EDGE            (0)
    detail::passThrought,    // WRAP_CLAMP_TO_BORDER          (1) —— 恒等/穿透
    glm::repeat,             // WRAP_REPEAT                   (2)
    glm::mirrorRepeat,       // WRAP_MIRROR_REPEAT            (3)
    glm::mirrorClamp,        // WRAP_MIRROR_CLAMP_TO_EDGE     (4)
    glm::mirrorClamp         // WRAP_MIRROR_CLAMP_TO_BORDER   (5) —— 与 4 复用同一函数
};
```

`static_assert` 在 `sampler.inl:31` 保证表长度与 `WRAP_COUNT` 一致。枚举顺序与表下标对齐（`WRAP_CLAMP_TO_EDGE=0 … WRAP_MIRROR_CLAMP_TO_BORDER=5`，见 `sampler.hpp:13-18`），所以下标本身没有错位。**问题出在被指向的函数的语义。**

---

## 2. 各 wrap 模式的实际公式（状态转移）

记 wrap 输入为 `s`（归一化坐标分量），输出为 `w(s)`。以下公式均来自源码，而非猜测。

| 模式 | 表项 | 实际公式 | 源码位置 |
|---|---|---|---|
| CLAMP_TO_EDGE | `glm::clamp` | `w = min(max(s,0),1)` | `external/glm/ext/scalar_common.inl:124-128` |
| CLAMP_TO_BORDER | `detail::passThrought` | `w = s`（原样） | `gli/core/sampler.inl:7-11` |
| REPEAT | `glm::repeat` | `w = s - floor(s)` | `external/glm/ext/scalar_common.inl:130-134`；实现 `external/glm/detail/func_common.inl:185-191` |
| MIRROR_REPEAT | `glm::mirrorRepeat` | 见下式 | `external/glm/ext/scalar_common.inl:142-151` |
| MIRROR_CLAMP_TO_EDGE | `glm::mirrorClamp` | `w = fract(|s|) = |s| - floor(|s|)` | `external/glm/ext/scalar_common.inl:136-140` |
| MIRROR_CLAMP_TO_BORDER | `glm::mirrorClamp` | 同 MIRROR_CLAMP_TO_EDGE | `external/glm/ext/scalar_common.inl:136-140`（表项 `sampler.inl:29`） |

**MIRROR_REPEAT 的分段状态转移**（`scalar_common.inl:143-151`）：

```
A   = |s|
k   = floor(A)                 // 段号
r   = A - k                    // 段内余量 ∈ [0,1)
m   = mod(k,2) + r             // mod 为 floored，见 §4
w   = (m >= 1) ? (1 - r) : r
```

即 `k` 为偶数段取 `r`，奇数段取 `1-r`，这正是 GL 的 mirrored-repeat。

**关键观察：`glm::mirrorClamp` 用的是 `fract(|s|)`，不是 `clamp(|s|,0,1)`。**

```
w = fract(|s|)
```

由此得到两个后果：

1. 当 `|s| <= 1` 时，`fract(|s|) = |s|`，行为正确（这就是"先镜像再夹到边缘"在该区间的正确形态）。
2. 当 `|s| > 1` 时，`fract` 会**周期性回绕**而不是**夹到 1**：例如 `fract(1.5)=0.5`、`fract(2)=0`、`fract(5)=0`。这时它把一个本应停在边缘的坐标重新卷回纹理内部，语义变成"单向 mirror-repeat"。

这也解释了 `sampler.inl:28-29` 为什么两个 mirror-clamp 模式能复用同一函数——但该函数本身并不提供 clamp。

> 旁证：GLM 自己的文档注释把 `mirrorClamp` 标成 "Simulate GL_MIRRORED_REPEAT OpenGL wrap mode"，又把 `mirrorRepeat` 标成 "Simulate GL_MIRROR_REPEAT"（`external/glm/ext/scalar_common.hpp:138-152`），标签本身是错乱/不精确的。依赖函数名判断语义并不可靠，必须以公式为准。

---

## 3. 坐标 → 纹素索引的映射（两种 nearest、两种 linear）

wrap 输出的 `w ∈ [0,1]`（或边界模式下可能越界）会被缩放为 `p = w·(N-1)`（`N` 为该级纹理宽度）。GLI 有两条不同的映射实现，由 `is_border(Wrap)` 选择（`sampler2d.inl:14`，`filter_compute.hpp:356-387`）。

### 3.1 NEAREST — border 路径（用于 CLAMP_TO_BORDER / MIRROR_CLAMP_TO_BORDER）

`gli/core/filter_compute.hpp:55-69`

```cpp
extent_type const TexelCoord = extent_type(round(SampleCoordWrap * TexelLast));   // :61
bool UseTexelCoord = in_interval(TexelCoord, 0, TexelDim - 1);                    // :62
if (all(UseTexelCoord)) Fetch(...); else return BorderColor;                       // :64-68
```

即 `idx = round(p)`，`idx ∉ [0,N-1]` → 边界色。辅助函数同构于 `coord.hpp:22-30`。

### 3.2 NEAREST — 非 border 路径（用于 CLAMP_TO_EDGE / REPEAT / MIRROR_REPEAT / MIRROR_CLAMP_TO_EDGE）

`gli/core/filter_compute.hpp:80-87`

```cpp
extent_type const TexelCoord(SampleCoordWrap * TexelLast + interpolate_type(0.5)); // :83  (截断，无区间检查)
return Fetch(Texture, TexelCoord, Layer, Face, Level);                              // :86
```

即 `idx = trunc(p + 0.5)`。对非负 `p` 与 `round(p)` 等价；由于这些 wrap 都保证 `w>=0`（见 §5），当前不会因负 `p` 的截断方向出错。

### 3.3 LINEAR — border 路径（CLAMP_TO_BORDER / MIRROR_CLAMP_TO_BORDER）

`gli/core/coord.hpp:67-85`（`make_coord_linear_border`）：

```cpp
ScaledCoord      = w * (N-1);              // :74
ScaledCoordFloor = floor(ScaledCoord);     // :75
ScaledCoordCeil  = ceil(ScaledCoord);      // :76
Blend            = ScaledCoord - Floor;    // :78
UseTexelFloor/Ceil = in_interval(index,0,N-1);   // :81-82
```

越界分量用边界色；这是正确的 clamp-to-border 线性插值（边界纹素与边界色混合）。

### 3.4 LINEAR — 非 border 路径（CLAMP_TO_EDGE / REPEAT / MIRROR_REPEAT / MIRROR_CLAMP_TO_EDGE）

`gli/core/coord.hpp:47-65`（`make_coord_linear`）：

```cpp
ScaledCoord      = w * (N-1);                        // :54
ScaledCoordFloor = extent_type(ScaledCoord);         // :55  截断（=floor，仅对 p>=0 成立）
ScaledCoordCeil  = extent_type(ScaledCoord + 0.5);   // :56  注意：这是"四舍五入"，不是 ceil
Blend            = ScaledCoord - ScaledCoordFloor;   // :60
```

`ScaledCoordCeil` 取的是 `trunc(p+0.5)`（即 round），而不是 `floor(p)+1` 或 `ceil(p)`（`coord.hpp:57-58` 的 `floor/ceil` 版本被注释掉了）。后果：当 `frac(p) < 0.5` 时 `TexelFloor == TexelCeil`，`mix(T,T,blend)` 仍是 `T`，**没有做插值**，线性过滤退化为"前半格取低纹素"的最近邻。这是与边界整数坐标直接相关的缺陷（见 §6 例 15/16）。

---

## 4. 负数取模与浮点舍入的实际行为

### 4.1 取模用的是 floored mod，不是 C 的截断 fmod

- `glm::fract(x)` 的实现是 `x - floor(x)`（`external/glm/detail/func_common.inl:185-191`）。
- `glm::mod(a,b)` 的实现是 `a - b * floor(a/b)`（`func_common.inl:211-219`）。

因此对负数，结果落在 `[0, b)` 而不是带除号符号：

| x | `floor(x)` | `x-floor(x)`（GLM `repeat/fract`） | 若用截断 `fmod(x,1)` |
|---|---|---|---|
| -0.25 | -1 | **0.75** | -0.25 |
| -1.0 | -1 | **0.0** | -0.0 |
| -1.5 | -2 | **0.5** | -0.5 |
| -2.0 | -2 | **0.0** | -0.0 |

`mod` 同样：实测 `mod(-1,2)=1`、`mod(-0.5,2)=1.5`、`mod(-3,2)=1`（而不是 `-1`、`-0.5`）。
**结论：REPEAT 的负坐标处理是正确的 floored 取模，与 GL 语义一致；不存在"负数取模返回负数"的 bug。**
在 `mirrorRepeat` 中，`mod` 的操作数是 `floor(|s|) >= 0`，所以"负数取模"这一潜在陷阱根本不会被触发（`scalar_common.inl:146`）。

### 4.2 浮点舍入：极小负数会让 `fract` 变成精确的 1.0

`float32` 的 `eps = 1.1920929e-07`，紧邻 1.0 往下可表示的数是 `1 - 2^-24 = 0.99999994`。因为 `fract(s)=s-floor(s)`，对极小负数 `floor(s)=-1`，于是 `s-floor(s)=1 - |s|`，这个值在 float32 下会被舍入：

| s（输入，float32） | `s - floor(s)` 数学值 | 实测 `fract(s)`（float32） |
|---|---|---|
| -1e-7 | 1 - 1e-7 = 0.9999999 | **0.99999988079071044922** |
| -5.96046448e-8（=-2^-24） | 1 - 2^-24 | **0.99999994039535522461** |
| -1e-8 | 1 - 1e-8 | **1.0（精确）** |
| -0.0 | 1 - 0 = 1（floor(-0)=0 时为 0） | **0.0** |

要点：

- `fract(-1e-8)` 在 float32 下**正好等于 1.0**，结果落在半开区间 `[0,1)` 之外。这是一个不变量被破坏的事件：wrap 约定输出 `[0,1)`，但这里输出了 1.0。
- 就纹素索引而言它"碰巧无害"：`round(1.0·(N-1)) = N-1`，与极限值 `1-ε → N-1` 相同。但任何以 `w<1` 为前提的下游代码都可能被它破坏（例如将来把坐标直接当纹理采样位置时）。
- **不要把 1.0 强制改回 0**：数学上 `-1e-8 mod 1 ≈ 1`，正确纹素是 `N-1`（接缝上沿），改成 0 反而会跳到另一侧。因此这里应"记录为已知的 1-ULP 行为"，而不是简单修正。
- `mirrorClamp`/`mirrorRepeat` 先取 `abs`（`scalar_common.inl:139,145`），输入先变为正数，不会出现 `1-|s|` 的舍入，所以 `mirrorClamp(-1e-8)=1e-8`，没有此问题。**该舍入陷阱只暴露在 REPEAT 上。**

### 4.3 双精度被窄化为 float（精度损失）

`sampler` 基类的函数指针类型是 `float(*)(float const&)`（`gli/sampler.hpp:40`）。`dsampler2D` 的坐标是 `double`，在 `sampler2d.inl:60` 传给 `Wrap` 时被窄化为 `float`。实测：`s = 1 - 1e-10`（double）经 `dsampler2D` 走 wrap 后结果与 `(float)s == 1.0f` 一致（被当成 1.0 → repeat 返回 0，落到 `T0`），丢失了 double 本应得到的接近 1 的信息（应为 `T3`）。这是 `double` 采样路径的精度缺陷，但优先级低于 §5/§6 的语义错误。

---

## 5. 各模式在边缘 / 整数坐标的结果（解析结论）

设 `N` 为宽度，`p = w·(N-1)`，纹素 `T0..T_{N-1}`。

| 模式 | `s = 0` | `s` 为负整数 `k` | `s → 0⁻` | `|s|>1` 时 | 边界色是否可达 |
|---|---|---|---|---|
| CLAMP_TO_EDGE | `T0` | `T0`（含 s=-1:-0.25 等） | `T0` | 夹到 0/1，`T0`/`T_{N-1}` | 不适用 |
| CLAMP_TO_BORDER | `T0` | 通常 `T0`；当 `s < -1/(2(N-1))` 起最近邻转边界色 | 左侧混入边界色 | 越界→边界色（正负对称） | **可达**（穿透 + 越界检测） |
| REPEAT | `T0` | `k` 为整数 → `w=0 → T0`；但 `k` 的**左极限** → `T_{N-1}`（接缝） | `T_{N-1}` | 周期回绕 | 不适用 |
| MIRROR_REPEAT | `T0` | `|k|` 偶→`T0`，`|k|` 奇→`T_{N-1}` | `T_{N-1}` | 正确镜像周期 | 不适用 |
| MIRROR_CLAMP_TO_EDGE | `T0` | **错误**：`|k|>1` 时回绕而不是夹到 `T_{N-1}` | `T0`（`|s|<1` 正确） | **错误**：`fract(|s|)` 回绕 | 不适用 |
| MIRROR_CLAMP_TO_BORDER | `T0` | 同 MIRROR_CLAMP_TO_EDGE（错误） | `T0` | **错误**：永不越界 | **不可达（缺陷）** |

关键点：

- **CLAMP_TO_EDGE**：数学上恒等 `min(max(s,0),1)`，负坐标全部落到 `T0`，整数/半整数边界都连续。正确。
- **REPEAT**：在每个整数 `s=k` 处不连续（接缝），这是 repeat 的固有性质；`s=0` 取 `T0`、`s→0⁻` 取 `T_{N-1}`，属于正确语义。
- **MIRROR_REPEAT**：在整数处 `|k|` 奇偶决定落在哪一端；`s=0` 与 `s→0⁻` 分别落在两端（镜像换向的固有接缝），正确。
- **MIRROR_CLAMP_TO_EDGE / _BORDER**：`|s|<=1` 区间正确；`|s|>1` 全部错误（应停在边缘/边界，实际回绕）。特别地 `_BORDER` 因为 `fract(|s|) ∈ [0,1)` 永不越界，**边界色分支是死代码**。

---

## 6. 可复核的坐标例子（公式 ↔ 源文件位置 ↔ 实测结果）

**统一测试纹理**：`gli::texture2d`，`FORMAT_RGBA8_UNORM_PACK8`，尺寸 `4×1`，`N=4`。
写入纹素 `R` 依次为 `T0=0.24706, T1=0.49804, T2=0.74902, T3=1.00000`（UNORM8 量化结果）；边界色 `BorderColor=(0,0,1,1)`（蓝，`R=0`）。
`p = w·(N-1) = w·3`。实测由仓库自带 GLM/GLI 运行得到（程序见 §9）。

### 6.1 NEAREST

| # | 输入 `s` | 模式 | wrap 公式（源位置） | `w` 实测 | `p` | 纹素/边界 | 实测 `R` | 判定 |
|---|---|---|---|---|---|---|---|---|
| 1 | -0.25 | REPEAT | `s-floor(s)`（`ext/scalar_common.inl:131`） | 0.75 | 2.25 | T2 | 0.74902 | ✅ 正确 |
| 2 | -1.0 | REPEAT | 同上 | 0.0 | 0 | T0 | 0.24706 | ✅（整数接缝取 T0） |
| 3 | -1e-7 | REPEAT | 同上（float 舍入 §4.2） | 0.99999988 | 2.9999996 | T3 | 1.00000 | ✅（左极限→接缝上沿） |
| 4 | -1e-8 | REPEAT | 同上，float32 舍入为 **1.0** | 1.0（精确） | 3.0 | T3 | 1.00000 | ⚠ `w` 越出 `[0,1)`，索引碰巧相同 |
| 5 | -1.0 | MIRROR_REPEAT | `k=floor(|s|)=1` 奇→`1-r`（`scalar_common.inl:143-151`） | 1.0 | 3 | T3 | 1.00000 | ✅ |
| 6 | -1.5 | MIRROR_REPEAT | `k=2` 偶→`r=0.5` | 0.5 | 1.5 | T2 | 0.74902 | ✅ |
| 7 | -1.5 | MIRROR_CLAMP_TO_EDGE | `fract(|s|)`（`scalar_common.inl:137`） | 0.5 | 1.5 | **T2** | 0.74902 | ❌ 应 `clamp(1.5,0,1)=1 → T3` |
| 8 | -2.0 | MIRROR_CLAMP_TO_EDGE | `fract(2)=0` | 0.0 | 0 | **T0** | 0.24706 | ❌ 应 `1 → T3` |
| 9 | +1.25 | MIRROR_CLAMP_TO_EDGE | `fract(1.25)=0.25` | 0.25 | 0.75 | **T1** | 0.49804 | ❌（正坐标同样错）应 `1 → T3` |
| 10 | -5.0 | MIRROR_CLAMP_TO_BORDER | `fract(5)=0`（`sampler.inl:29`） | 0.0 | 0 | **T0** | 0.24706 | ❌ 应边界色（|s|>1） |
| 11 | -0.25 | CLAMP_TO_EDGE | `clamp(s,0,1)`（`scalar_common.inl:125`） | 0 | 0 | T0 | 0.24706 | ✅ |
| 12 | -1.0 | CLAMP_TO_BORDER | 穿透 `w=s`（`sampler.inl:8`）+ `round(-3)=-3` 越界（`filter_compute.hpp:61-68`） | -1.0 | -3 | 边界色 | 0.00000(蓝) | ✅ |
| 13 | -1e-7 | CLAMP_TO_BORDER | 穿透；`round(-3e-7)=0` 落在区间内 | -1e-7 | -3e-7 | T0 | 0.24706 | ✅（仍在半纹素内） |
| 14 | 0.0 | MIRROR_CLAMP_TO_BORDER | `fract(0)=0` | 0.0 | 0 | T0 | 0.24706 | ⚠ 该模式永不产生边界色 |

最近邻边界切换阈值（本例 `N=4`）：`p` 的越界判据是 `round(p) ∉ [0,3]`，即 `p < -0.5` 或 `p > 3.5`，对应 `s < -1/6 ≈ -0.167` 或 `s > 7/6 ≈ 1.167`。实测 `s=1.1 → T3`、`s=1.2 → 边界色`，与阈值一致（`filter_compute.hpp:61-62`）。

### 6.2 LINEAR（同一 4×1 纹理）

| # | 输入 `s` | 模式 | 坐标映射（源位置） | `p` | floor/ceil/blend | 实测 `R` | 真实双线性期望 | 判定 |
|---|---|---|---|---|---|---|---|---|
| 15 | +0.1 | CLAMP_TO_EDGE | `make_coord_linear`：`floor=trunc(p)`、`ceil=trunc(p+0.5)`（`coord.hpp:55-56`） | 0.3 | 0 / 0 / 0.3 | 0.24706 (T0) | 0.32235¹ | ❌ 未插值（`ceil==floor`） |
| 16 | -0.9 | REPEAT | `w=fract(-0.9)=0.1` 后同上 | 0.3 | 0 / 0 / 0.3 | 0.24706 (T0) | `0.24706+0.3·(0.49804-0.24706)=0.32235`¹ | ❌ 同上（负坐标经 repeat 后暴露同一缺陷） |
| 17 | -0.2 | CLAMP_TO_BORDER | `make_coord_linear_border`：`floor=-1,ceil=0,blend=0.4`（`coord.hpp:74-82`） | -0.6 | -1 / 0 / 0.4 | 0.09882 | `mix(B,T0,0.4)=0.4·0.24706` | ✅ |
| 18 | -0.1 | CLAMP_TO_BORDER | 同上，`blend=0.7` | -0.3 | -1 / 0 / 0.7 | 0.17294 | `0.7·0.24706` | ✅ |
| 19 | -1e-7 | CLAMP_TO_BORDER | `floor=-1,ceil=-0,blend≈1` | ≈0⁻ | -1 / 0 / ~1 | 0.24706 | → T0（左极限） | ✅ |

¹ 期望值按标准双线性 `mix(T0,T1,frac(p))` 计算：`frac(0.3)=0.3`，故 `T0 + 0.3·(T1-T0) = 0.24706 + 0.3·(0.49804-0.24706) = 0.32235`。实测 0.24706 表明 `ceil` 被错误地算成 0、退化成 `T0`。

例 17/18 说明：**border 线性路径本身是正确的**——它在负侧用 `floor/ceil`（`coord.hpp:75-76`）得到 `floor=-1`（越界→边界色）与 `ceil=0`（`T0`），按 `blend` 混合。这与 GL 在边缘处"边界色与边缘纹素线性混合"的行为一致。

例 15/16 则是**非 border 线性路径**的缺陷：`coord.hpp:56` 用 `trunc(p+0.5)` 当"上纹素"，导致 `frac(p)<0.5` 时上下纹素相同、插值失效。该缺陷对正坐标同样成立（例 15 的 `s=+0.1`），只是负坐标经 `repeat` 后（例 16）会以同样的方式暴露。

---

## 7. 缺陷清单（按严重度）

1. **【高】`WRAP_MIRROR_CLAMP_TO_EDGE` 在 `|s|>1` 时回绕而非夹取**（`sampler.inl:28` → `scalar_common.inl:137`）。
   `glm::mirrorClamp = fract(|s|)`，违背 mirror-clamp-to-edge 语义。实测例 7/8/9。

2. **【高】`WRAP_MIRROR_CLAMP_TO_BORDER` 的边界色是死代码**（`sampler.inl:29` 复用 `glm::mirrorClamp`，输出恒 `∈[0,1)`）。
   因为永不越界，`is_border`/`make_coord_linear_border` 的越界分支永不命中，`|s|>1` 时给出内部纹素而非边界色。实测例 10/14。

3. **【中】非 border 线性坐标量化缺陷**（`coord.hpp:56`：`ceil` 用 `trunc(p+0.5)` 而非 `floor(p)+1`）。
   在 `frac(p)<0.5` 时线性过滤退化为最近邻（例 15/16）。这是"边界附近恰好非整数"坐标的可感知错误。

4. **【中/低】double 采样器坐标被窄化为 float**（`sampler.hpp:40` `float(*)(float const&)`）。
   `dsampler2D` 丢失双精度（§4.3）。

5. **【低/记录】REPEAT 在极小负数时 `fract` 返回精确 1.0**（§4.2，例 4）。
   当前对纹素索引无害，但破坏 `w∈[0,1)` 不变量；**不应**通过改回 0 来"修复"。

6. **【旁证】GLM 文档注释错标**（`scalar_common.hpp:138-152`），易误导维护者。

---

## 8. 最小修复建议

### 修复 A（主修）— 让两个 mirror-clamp 模式各自拥有正确语义

在 `gli/core/sampler.inl` 的 `detail` 命名空间中新增两个函数，并把表项改指向它们（不动 vendored GLM）：

```cpp
namespace detail
{
    template <typename T>
    inline T mirror_clamp_to_edge(T const& s)
    {
        T const a = glm::abs(s);                 // 先镜像
        return a < T(1) ? a : T(1);              // 再夹到 [0,1]（等价 clamp(a,0,1)）
    }

    template <typename T>
    inline T mirror_clamp_to_border(T const& s)
    {
        T const a = glm::abs(s);
        // |s|<=1：镜像后落在 [0,1]；|s|>1：返回一个 >1 的值，让 border 过滤器的越界检测命中
        return a <= T(1) ? a : (a + T(1));
    }
}
```

（`glm::abs` 已随 `#include <glm/gtx/wrap.hpp>` 可用，见 `sampler.inl:2`；无需新增 `<cmath>`。）

表改为：

```cpp
static wrap_type Table[] =
{
    glm::clamp,
    detail::passThrought,
    glm::repeat,
    glm::mirrorRepeat,
    detail::mirror_clamp_to_edge,     // 取代 glm::mirrorClamp
    detail::mirror_clamp_to_border     // 取代 glm::mirrorClamp
};
```

有效性论证：

- `mirror_clamp_to_edge` 输出恒 `∈[0,1]`，走非 border 路径（`make_coord_linear` / `nearest` 非 border 变体），不再回绕：例 7 得 `1→T3`、例 8 得 `1→T3`、例 9 得 `1→T3`。
- `mirror_clamp_to_border` 在 `|s|<=1` 返回 `[0,1]` 内的镜像值；`|s|>1` 返回 `a+1 > 1`，使 `p=(a+1)(N-1)` 的两个 floor/ceil 均越界，从而稳定命中边界色：例 10 得边界色、`s=-1.5` 同理得边界色。
- `|s|=1` 归入"在范围内"，返回 1.0 → `T_{N-1}`，与"边界外才用边界色"一致。

### 修复 B（非 border 线性量化）

把 `gli/core/coord.hpp:55-56` 的"截断 + 四舍五入"恢复为真正的 `floor` / `ceil`（`coord.hpp:57-58` 已把正确写法注释掉，可直接启用）：

```cpp
// 原（有缺陷）: Coord.TexelFloor = extent_type(ScaledCoord);      // trunc
//             : Coord.TexelCeil  = extent_type(ScaledCoord + 0.5); // round，非 ceil
normalized_type const ScaledCoordFloor(floor(ScaledCoord));   // :55
normalized_type const ScaledCoordCeil (ceil(ScaledCoord));    // :56
Coord.Blend      = ScaledCoord - ScaledCoordFloor;            // :60
Coord.TexelFloor = extent_type(ScaledCoordFloor);             // :61
Coord.TexelCeil  = extent_type(ScaledCoordCeil);              // :62
```

要点：非 border 路径的 `w ∈ [0,1]`（`clamp`/`repeat`/`mirrorRepeat` 都保证），故 `p = w·(N-1) ≤ N-1`，`ceil(p)` 最大取到 `N-1`，不会越过末纹素，无需额外 `min` 保护。整数坐标 `p=3`（如 `CLAMP_TO_EDGE` 的 `s=1`）时 `ceil==floor==3`、`Blend=0`，仍退化为单纹素 `T3`；小数坐标 `p=0.3` 时 `floor=0, ceil=1`，`mix` 恢复真正的双线性（例 15 期望值 0.32235）。

### 修复 C（double 精度）

把 `gli/sampler.hpp:40` 的
```cpp
typedef float(*wrap_type)(float const& SamplerCoord);
```
改为
```cpp
typedef double(*wrap_type)(double const& SamplerCoord);
```
`glm::clamp` / `glm::repeat` / `glm::mirrorRepeat` 都是模板，会实例化为 `double(*)(double const&)`；`detail::passThrought` 也是模板。float 采样器把 `float` 传入 `double` 参数只是加宽，不会截断；返回后再赋给 `float`。若担心 float 路径的二次舍入，可改为把 `wrap_type` 模板化到 `interpolate_type`（更大改动，作为可选项）。

### 修复 D（记录，不改）

REPEAT 的 `fract(-1e-8) → 1.0`（§4.2）保持现状并加注释说明：索引结果与左极限一致（`T_{N-1}`），强迫归一化到 0 会跳到错误的接缝一侧。

---

## 9. 复现方法（可复核）

将以下程序保存为 `probe.cpp`，用仓库自带头文件编译运行：

```cpp
#include <gli/sampler2d.hpp>
#include <cstdio>
using namespace gli;
int main(){
  texture2d Tex(FORMAT_RGBA8_UNORM_PACK8, texture2d::extent_type(4,1), 1);   // N=4
  struct E{float s; int m; const char* nm; int filt;};
  E es[]={
    {-0.25f,2,"REPEAT NEAREST",0},{-1.0f,2,"REPEAT NEAREST",0},
    {-1e-7f,2,"REPEAT NEAREST",0},{-1e-8f,2,"REPEAT NEAREST",0},
    {-1.0f,3,"MIRROR_REPEAT NEAREST",0},{-1.5f,3,"MIRROR_REPEAT NEAREST",0},
    {-1.5f,4,"MIRROR_CLAMP_EDGE NEAREST",0},{1.25f,4,"MIRROR_CLAMP_EDGE NEAREST",0},
    {-2.0f,4,"MIRROR_CLAMP_EDGE NEAREST",0},{-5.0f,5,"MIRROR_CLAMP_BORDER NEAREST",0},
    {-0.25f,0,"CLAMP_EDGE NEAREST",0},{-1.0f,1,"CLAMP_BORDER NEAREST",0},
    {-1e-7f,1,"CLAMP_BORDER NEAREST",0},
    {0.1f,0,"CLAMP_EDGE LINEAR",1},{-0.9f,2,"REPEAT LINEAR",1},
    {-0.2f,1,"CLAMP_BORDER LINEAR",1},{-0.1f,1,"CLAMP_BORDER LINEAR",1},
    {-1e-7f,1,"CLAMP_BORDER LINEAR",1}
  };
  for(auto&e:es){
    filter F = e.filt?FILTER_LINEAR:FILTER_NEAREST;
    fsampler2D S(Tex,(wrap)e.m,F,F,vec4(0,0,1,1));
    for(int i=0;i<4;i++) S.texel_write(texture2d::extent_type(i,0),0,vec4((i+1)/4.0f,0,0,1));
    vec4 t=S.texture_lod(fsampler2D::normalized_type(e.s,0.5f),0.0f);
    printf("%-28s s=%-10.7g -> R=%.5f\n",e.nm,(double)e.s,(double)t.x);
  }
}
```

编译命令（与本次诊断一致）：

```bash
g++ -std=c++11 -I. -Iexternal -O2 probe.cpp -o probe && ./probe
```

实测输出（纹素 `R` 应为 `T0=0.24706,T1=0.49804,T2=0.74902,T3=1.00000`，边界色 `R=0`）：

```
REPEAT NEAREST               s=-0.25     -> R=0.74902   (T2, 正确)
REPEAT NEAREST               s=-1        -> R=0.24706   (T0, 接缝取 T0)
REPEAT NEAREST               s=-1e-07    -> R=1.00000   (T3, 左极限)
REPEAT NEAREST               s=-1e-08    -> R=1.00000   (T3, fract 精确 1.0)
MIRROR_REPEAT NEAREST        s=-1        -> R=1.00000   (T3, 奇段→1)
MIRROR_REPEAT NEAREST        s=-1.5      -> R=0.74902   (T2, 偶段→0.5)
MIRROR_CLAMP_EDGE NEAREST    s=-1.5      -> R=0.74902   (T2, 错误: 应 T3)
MIRROR_CLAMP_EDGE NEAREST    s=1.25      -> R=0.49804   (T1, 错误: 应 T3)
MIRROR_CLAMP_EDGE NEAREST    s=-2        -> R=0.24706   (T0, 错误: 应 T3)
MIRROR_CLAMP_BORDER NEAREST  s=-5        -> R=0.24706   (T0, 错误: 应边界色)
CLAMP_EDGE NEAREST           s=-0.25     -> R=0.24706   (T0, 正确)
CLAMP_BORDER NEAREST         s=-1        -> R=0.00000   (边界色, 正确)
CLAMP_BORDER NEAREST         s=-1e-07    -> R=0.24706   (T0, 半纹素内, 正确)
CLAMP_EDGE LINEAR            s=0.1       -> R=0.24706   (未插值; 双线性应 0.32235)
REPEAT LINEAR                s=-0.9      -> R=0.24706   (同上)
CLAMP_BORDER LINEAR          s=-0.2      -> R=0.09882   (mix(边界,T0,0.4), 正确)
CLAMP_BORDER LINEAR          s=-0.1      -> R=0.17294   (mix(边界,T0,0.7), 正确)
CLAMP_BORDER LINEAR          s=-1e-07    -> R=0.24706   (左极限→T0, 正确)
```

---

## 10. 证据索引（源码位置汇总）

| 主题 | 文件:行 |
|---|---|
| wrap 枚举 / 顺序 | `gli/sampler.hpp:11-19` |
| `is_border`（边界色判定） | `gli/sampler.hpp:27-30` |
| wrap 函数指针类型（float 窄化） | `gli/sampler.hpp:40` |
| pass-through | `gli/core/sampler.inl:7-11` |
| wrap 分派表（mirrorClamp 复用） | `gli/core/sampler.inl:20-34` |
| 2D wrap 应用 | `gli/core/sampler2d.inl:60-61`（其余维度 `core/*.inl:59`） |
| filter 选择（border 标志） | `gli/core/sampler2d.inl:14`、`gli/core/filter_compute.hpp:356-387` |
| nearest border（round+区间） | `gli/core/filter_compute.hpp:55-69` |
| nearest 非 border（trunc(p+0.5)） | `gli/core/filter_compute.hpp:80-87` |
| linear 非 border 坐标量化 | `gli/core/coord.hpp:47-65`（缺陷在 `:56`） |
| linear border（floor/ceil+区间） | `gli/core/coord.hpp:67-85` |
| `glm::clamp` 一元 | `external/glm/ext/scalar_common.inl:124-128` |
| `glm::repeat` | `external/glm/ext/scalar_common.inl:130-134` |
| `glm::mirrorClamp` | `external/glm/ext/scalar_common.inl:136-140` |
| `glm::mirrorRepeat` | `external/glm/ext/scalar_common.inl:142-151` |
| `fract = x - floor(x)` | `external/glm/detail/func_common.inl:185-191` |
| `mod = a - b*floor(a/b)` | `external/glm/detail/func_common.inl:211-219` |
| GLM 文档注释错标 | `external/glm/ext/scalar_common.hpp:138-152` |
| 现有 wrap 测试（未覆盖负坐标语义） | `test/core/core_sampler_wrap.cpp:66-110` |

> 注：`test/core/core_sampler_wrap.cpp` 的 `wrap_mirror` 用例实际构造的是 `WRAP_REPEAT`（第 78 行），用 32×32 纯色纹理 + `epsilon 0.01` 断言，**无法区分 mirror-clamp 的 `T2`/`T3` 或边界色**，因此未能发现上述缺陷。这也是建议新增针对性边界测试（用可区分颜色 + 1D/极小尺寸纹理）的原因。
