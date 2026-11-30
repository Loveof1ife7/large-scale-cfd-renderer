# Large-Scale CFD Renderer

`prepare` 把 OpenFOAM 单步速度场转成磁盘八叉树，`render` 在限额页池和显存体块槽下生成一张直接体绘制图像。子项目抽取 Voreen 的外存机制，并用原版 OpenCL 路径做对照。[架构与源码](docs/architecture.md)

## 最小示例

在此仓库根目录执行。CPU 构建需要 GNU Make 和 C++17 编译器，GPU 构建还需要 CUDA Toolkit。读 OpenFOAM 需要带 NumPy 和 VTK 的 Python 3.10 或更新版本。`CFD_PYTHON` 可指定相应的解释器，例如 ParaView 的 `pvpython`。用 `CUDA_NVCC=/path/to/nvcc` 或 `CUDA_ARCH=sm_86` 可指定 CUDA 编译器和设备架构。[构建目标](Makefile)

```bash
make
make gpu

case_dir=/path/to/openfoam/case
out=$(mktemp -d)
build/cfd-render prepare "$case_dir" "$out/tree" \
  --time 56.5 --spacing 12.5 3 12.5 --partitions 0 1
build/cfd-render-gpu render "$out/tree" "$out/speed.ppm" \
  320 220 4 2 --gpu
```

去掉 `--partitions` 会读取全部分区。可提供 `--dimensions NX NY NZ --origin OX OY OZ`，用已知网格省去边界扫描。`origin` 是第一个体素中心。`--tile-voxels` 限制一次探测的网格点数。`--scratch` 指定暂存分桶的磁盘位置。[预处理入口](prepare.py)

`render` 的位置参数依次为图像宽高、RAM 页数和体块槽数。一个槽是 `128 KiB`，RAM 页默认为 2 个砖块，`--page-bricks` 可调整页粒度。默认使用最细层、正交相机和内置传递函数。固定视角或复验 I/O 时，可用 `-1 DX DY DZ` 指定最细层和射线方向，用 `--request-order direct` 与默认按页分组对照。[命令入口](main.cpp)

`--transfer FILE` 使用物理速度和归一化 `R G B A` 文本键，每行一个键。`--step` 指定射线步长，`--opacity-reference-step` 指定传递函数不透明度对应的距离。保留的 `build RAW MASK ...` 可接已有的规则体，`render --dense RAW MASK` 可用同一网格和相机出 CPU 参考图。两者的输入都按 X 最快排列，`MASK` 为 `uint8`，`-` 表示全部有效。[算法及数据契约](docs/method.md)

## 文档导航

- **架构**记录模块边界、格式和两条实际调用链。[architecture.md](docs/architecture.md)
- **算法**记录分区采样、有效覆盖、LOD、DVR 和缺块续跑。[method.md](docs/method.md)
- **原版对照**保留 Voreen 原生 `.vvod` 与 OpenCL 运行入口。[native/README.md](native/README.md)
- **取舍与验证**记录路线、GPU 对照和外存压力测试。[decision.md](docs/decision.md) · [runs/README.md](runs/README.md) · [WORKLOG.md](WORKLOG.md) · [TODO.md](TODO.md)

## 来源与许可

本项目参考 Voreen 的磁盘八叉树、按需体块上传和 GPU 射线续跑机制。原生建树与 OpenCL 对照使用独立的 Voreen 源码或发行版。此仓库使用 GNU GPL v2，并附带 Voreen 的版权声明。[Voreen 参考版本](https://github.com/voreen-project/voreen/tree/bf30d9ce04111c3bc96654916fa2eacebf1145b3) · [许可证](LICENSE)
