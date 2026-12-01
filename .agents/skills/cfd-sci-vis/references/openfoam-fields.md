# OpenFOAM 字段参考

本表对应这个项目的 OpenFOAM 7 算例，以 `processor1/56.5` 的文件头为依据。迁移到其他算例时重新检查 `class`、`dimensions` 和求解器定义。

`dimensions` 的七个指数依次表示质量、长度、时间、温度、物质的量、电流和发光强度。例如 `[0 1 -1 0 0 0 0]` 表示 m/s。`volScalarField` 是单元标量，`volVectorField` 是单元矢量，`surfaceScalarField` 是面标量。[OpenFOAM 7 文件格式](https://doc.cfd.direct/openfoam/user-guide-v7/basic-file-format)

## 网格与时间目录

- 每个分区的 `constant/polyMesh` 保存网格的几何和连接关系。`points` 给出顶点坐标，`faces` 给出每个面的顶点编号，`owner` 和 `neighbour` 将面关联到单元，`boundary` 将边界面归入各边界块。
- `56.5/` 和 `57/` 保存对应时刻的场文件。单元场（如 `p_rgh`）的 `internalField` 按分区内的单元编号排列，面场（如 `phi`）的 `internalField` 按内部面编号排列。
- 本项目的 `processor0` 和 `processor1` 在 `56.5` 与 `57` 两个时刻各自共用本分区的 `constant/polyMesh`。例如，`processor0/56.5/p_rgh` 和 `processor0/57/p_rgh` 各有 92,664 个内部值，同一行对应同一个单元。对其他算例，应先检查时间目录中的 `polyMesh` 更新和编号变化。字段条目数相等只说明列表长度相同。

## `processor` 编号与分区接口

### 编号与数据覆盖

- `processorN` 中的 `N` 是并行分区编号，对应求解时的 MPI rank。每个目录保存全域的一部分网格，以及速度、压力等场在这部分网格上的值。分析单元或面时，用「分区编号 + 局部编号」定位。例如，`processor0` 的 100 号单元和 `processor1` 的 100 号单元各自对应不同的网格单元。
- 本项目当前提供 `processor0` 和 `processor1`。读取同一时刻的两份分区，只能覆盖这两个子域。完整计算域需要该时刻的全部分区，或已重建的全域网格和场文件。与未提供分区相接的位置应标为数据覆盖边缘。

### 接口按邻居分区归组

- 全域网格的一个内部面，如果两侧单元分属不同分区，就成为这两个分区的接口面。同一对分区的接口面归入一个 `type processor` 边界块。`myProcNo` 是本分区编号，`neighbProcNo` 是对面分区编号，`startFace` 和 `nFaces` 分别给出本地 `faces` 中的起始编号和面数。
- `procBoundary0to1` 与 `procBoundary1to0` 是同一组 **5,994 个共享面**的两份本地记录。几何位置相同，`startFace` 分别为 `279719` 和 `274080`。合并两份分区时，这组面恢复为内部面。 [processor0 边界定义](../../../../processor0/constant/polyMesh/boundary) · [processor1 边界定义](../../../../processor1/constant/polyMesh/boundary)

| 分区 | 接口块数 | 邻居分区 |
|---|---:|---|
| `processor0` | 7 | 1、30、31、60、61、90、300 |
| `processor1` | 9 | 0、2、30、31、61、91、300、301、302 |

两个分区合并后，剩下 14 个接口块通向未提供的分区。`inlet`、`bottom`、`side`、`submarine` 等是按边界用途命名的物理边界块。`submarine` 在这两份分区中均为 `nFaces 0`，表示这两个分区内的船壁网格面数为零。

### 接口的几何形状

分区由许多三维单元拼成。一个几何侧面可以贴着多个邻居，同一个邻居接口也可以包含横向和竖向的网格面。沿 `Z = 2538 m` 作垂直剖面，蓝色的 `processor0` 和绿色的 `processor1` 之间是一条台阶线。在 `X = 89 m` 处，从 8 m 深往下走到 10 m 深，会穿过 `Y = −9 m` 的水平接口，从 `processor1` 进入 `processor0`。这块水平面约为 `4.17 m × 8.35 m`。 [实际网格剖面](../../../../visualization/processor0_processor1_interface.png)

## 字段分类矩阵

| 用途 | 单元标量 | 单元矢量 | 面标量 |
|---|---|---|---|
| 流动和水相 | `p`、`p_rgh`、`alpha.water` | `U` | `phi`、`alphaPhi0.water` |
| 温盐 | `TT`、`S`、`salinity` | — | — |
| 物性 | `rhok`、`Cp`、`kk`、`muu`、`Ds` | — | — |
| 上一求解时间步 | `TT_0`、`S_0` | `U_0` | `phi_0` |
| 时间离散历史 | `ddt0(rho)`、`ddt0(rho,S)` | `ddt0(rho,U)` | — |
| 面通量时间修正 | — | `ddtCorrDdt0(U)` | `ddtCorrDdt0(phi)` |
| 合计 | 15 | 4 | 4 |

## 当前物理场

| 字段 | 含义 | `dimensions` | 单位 |
|---|---|---|---|
| `U` | 三维速度矢量，分量为 `Ux`、`Uy`、`Uz` | `[0 1 -1 0 0 0 0]` | m/s |
| `p` | 含静水压力项的压力，参考值由算例给定 | `[1 -1 -2 0 0 0 0]` | Pa |
| `p_rgh` | 扣除静水压力项后的压力变量 | `[1 -1 -2 0 0 0 0]` | Pa |
| `phi` | 按网格面方向定义的有符号体积通量 | `[0 3 -1 0 0 0 0]` | m³/s |
| `alpha.water` | 水相体积分数，`1` 代表单元充满水 | `[0 0 0 0 0 0 0]` | 无量纲 |
| `alphaPhi0.water` | 水相体积分数方程保存的水相面体积通量 | `[0 3 -1 0 0 0 0]` | m³/s |
| `TT` | 温度，减去 273.15 可换算为摄氏度 | `[0 0 0 1 0 0 0]` | K |
| `S` | 水相盐度，标度由算例定义 | `[0 0 0 0 0 0 0]` | 无量纲 |
| `salinity` | 按水相体积分数加权的盐度，本例约等于 `S × alpha.water` | `[0 0 0 0 0 0 0]` | 无量纲 |
| `rhok` | 用于静水压力项的局部密度，在水气混合单元中随水相体积分数变化 | `[1 -3 0 0 0 0 0]` | kg/m³ |
| `Cp` | 定压比热容 | `[0 2 -2 -1 0 0 0]` | J/(kg·K) |
| `kk` | 导热系数 | `[1 1 -3 -1 0 0 0]` | W/(m·K) |
| `muu` | 动力黏度 | `[1 -1 -1 0 0 0 0]` | Pa·s |
| `Ds` | 按名称和量纲判断为盐度扩散系数 | `[0 2 -1 0 0 0 0]` | m²/s |

`U`、`p`、`p_rgh`、`phi` 和相名后缀 `.water` 属于常见 OpenFOAM 写法。这里的 `TT`、`kk`、`muu` 是本算例采用的名称，热物性接口常用 `T`、`kappa`、`mu`。特别要核对 `phi` 和 `rhok` 的量纲。可压缩求解器的 `phi` 可以是 kg/s，某些 Boussinesq 求解器的 `rhok` 是无量纲密度比。[热物性接口](https://cpp.openfoam.org/v7/classFoam_1_1thermophysicalPropertiesSelector.html) · [水相通量源码](https://cpp.openfoam.org/v7/VoF_2alphaEqn_8H_source.html) · [可压缩面通量源码](https://cpp.openfoam.org/v7/compressibleCreatePhi_8H_source.html) · [Boussinesq 密度定义](https://api.openfoam.com/2306/solvers_2heatTransfer_2buoyantBoussinesqPimpleFoam_2createFields_8H_source.html)

## 求解器历史字段

`_0` 表示上一求解时间步，两个保存快照之间可以包含多个求解步。`ddt` 表示时间导数，`Corr` 表示修正。`ddt0(...)` 和 `ddtCorrDdt0(...)` 保存 Crank–Nicolson 时间离散用的历史项。[上一时间步字段源码](https://cpp.openfoam.org/v7/GeometricField_8C_source.html) · [Crank–Nicolson 源码](https://cpp.openfoam.org/v7/CrankNicolsonDdtScheme_8C_source.html)

| 字段 | 含义 | `dimensions` | 单位 |
|---|---|---|---|
| `U_0` | 上一求解时间步的速度矢量 | `[0 1 -1 0 0 0 0]` | m/s |
| `TT_0` | 上一求解时间步的温度 | `[0 0 0 1 0 0 0]` | K |
| `S_0` | 上一求解时间步的盐度 | `[0 0 0 0 0 0 0]` | 无量纲 |
| `phi_0` | 上一求解时间步的面体积通量 | `[0 3 -1 0 0 0 0]` | m³/s |
| `ddt0(rho)` | 密度 `ρ` 的时间导数历史项 | `[1 -3 -1 0 0 0 0]` | kg/(m³·s) |
| `ddt0(rho,U)` | 单位体积动量 `ρU` 的时间导数历史项，矢量 | `[1 -2 -2 0 0 0 0]` | kg/(m²·s²) |
| `ddt0(rho,S)` | 密度加权盐度 `ρS` 的时间导数历史项 | `[1 -3 -1 0 0 0 0]` | kg/(m³·s) |
| `ddtCorrDdt0(U)` | 面通量时间修正所用的单元速度导数历史项，矢量 | `[0 1 -2 0 0 0 0]` | m/s² |
| `ddtCorrDdt0(phi)` | 面通量时间修正所用的面体积通量导数历史项 | `[0 3 -2 0 0 0 0]` | m³/s² |

## 本项目矩阵与核对示例

在 `processor1/56.5`，每个矢量按三个分量展开，单元矩阵和面矩阵均从 `internalField` 构建。

| 矩阵 | 当前物理场 | 包含历史字段 |
|---|---:|---:|
| 单元矩阵，一行一个单元 | 92,647 × 14 | 92,647 × 27 |
| 内部面矩阵，一行一个内部网格面 | 272,529 × 2 | 272,529 × 4 |

- `muu` 的内部值为 `uniform 0.001`。构造稠密矩阵时在所有单元行使用该值。
- `Cp` 的算术平均为 4003.445 J/(kg·K)，体积加权平均为 4000.946 J/(kg·K)。`rhok` 对应为 1022.437 和 1024.682 kg/m³。两个平均值的区别来自各网格单元体积不等。
- 水深按 `−y` 计算。实测 `p − p_rgh` 与 `rhok × 9.81 × 水深` 相符。分析水相盐度使用 `S`。`salinity` 与 `S × alpha.water` 的最大偏差为 0.000002。[静水压力项说明](https://doc.openfoam.com/2312/tools/processing/solvers/algorithm-p-rgh/)
- 项目提供 `processor0` 和 `processor1` 的 56.5 秒和 57.0 秒快照，每帧合计 185,311 个单元。网格引用其他分区，统计适用于已提供的区域。两份 `cellProcAddressing` 各有 1,517 项，当前各分区分别有 92,664 和 92,647 个单元。全局索引映射需要与当前网格匹配的寻址文件。
