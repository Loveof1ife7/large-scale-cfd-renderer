# Voreen 外存渲染子集

子项目沿用 Voreen 的磁盘八叉树与 OpenCL 渲染实现。先收窄构建和批处理入口，再以完整构建为基线验证成图及性能。`cfd-build-octree` 已接通规则体到原生 `.vvod`，GPU 侧由裁剪配置保留原版 `voreentool` 和 `SingleOctreeRaycasterCL`。[构建配置](voreen-cfd.cmake) · [建树入口](modules/cfd_batch/cfd-build-octree.cpp)

## 保留的路径

```text
OpenFOAM polyMesh + 56.5/U → 规则体 |U| 与物理映射（上游）
  ↓
cfd-build-octree
  VvdVolumeReader → VolumeDiskRaw
  → VolumeOctree::buildOctreeIteratively → OctreeBrickPoolManagerDisk
  → volume.vvod + nodebuffer.raw + brickBuffer/
  ↓
GPU 批处理图
  VvodVolumeReader → VolumeOctree
  ├→ OptimizedProxyGeometry（包围盒）→ MeshEntryExitPoints
  └→ SingleOctreeRaycasterCL ← 入点与出点
        renderFrame → render → traverseRay → 采样、合成、记录缺块
        updateBrickBuffer → 磁盘页 → RAM → 显存槽 → 细化续跑
      → CanvasRenderer → 图像
```

| 模块 | 抽取边界 | 源码 |
|---|---|---|
| Core | 磁盘规则体、分批切片建树、父块聚合、节点文件和磁盘页缓存 | [建树](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/src/core/datastructures/octree/volumeoctree.cpp#L700) · [缓存缺页](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/src/core/datastructures/octree/octreebrickpoolmanagerdisk.cpp#L475) |
| Base | 包围盒代理和 GPU 的入点、出点。包围盒模式避免代理几何请求整卷 `VolumeRAM` | [代理模式](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/modules/base/processors/proxygeometry/optimizedproxygeometry.cpp#L282) · [入点与出点](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/modules/base/processors/entryexitpoints/meshentryexitpoints.cpp#L188) |
| OpenCL | 压缩节点表、显存槽管理、分批上传、GPU 查树与 DVR 细化。保持原版数据布局、kernel、调度与 GL/CL 共享分支 | [节点表](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/modules/opencl/processors/singleoctreeraycastercl.cpp#L1070) · [上传](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/modules/opencl/processors/singleoctreeraycastercl.cpp#L1337) · [GPU 采样](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/modules/opencl/cl/singleoctreeraycaster.cl#L190) |
| OpenMP、DevIL、批处理上下文 | 并行建树、写图和建立 OpenGL 上下文。首版沿用 `voreentool` 的 Qt 上下文与网络执行器 | [OpenMP 配置](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/modules/openmp/openmp.cmake) · [批处理入口](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/apps/voreentool/voreentool.cpp#L117) |

这是构建配置级的子集，保留相关模块和 `voreen_core`，关闭 `voreenve` 和无关可选模块。编译链接独立检出的 Voreen 源码。[Voreen 参考版本](https://github.com/voreen-project/voreen/tree/bf30d9ce04111c3bc96654916fa2eacebf1145b3)

## 构建并生成原生八叉树

在本仓库根目录运行。将 `voreen_checkout` 指向单独检出的 Voreen 仓库根目录。构建需要 Voreen 的 Qt 5、OpenGL、Boost 和 DevIL 开发依赖，以及 OpenCL 头文件和 loader。GPU 成图还需要 OpenCL GPU 设备和图形上下文。[裁剪配置](voreen-cfd.cmake)

```bash
voreen_checkout=/path/to/voreen
cmake -S "$voreen_checkout/voreen" -B build/voreen-native -C "$PWD/native/voreen-cfd.cmake"
cmake --build build/voreen-native --config Release --target cfd-build-octree voreentool

# Linux 单配置构建的输出路径。最后三个参数依次是页大小 MiB、
# 建树磁盘页池的 RAM 预算 MiB 和建树线程数。
build/voreen-native/bin/cfd-build-octree prepared-speed.vvd new-dataset 32 512 8
```

`prepared-speed.vvd` 指向单通道 `uint16` RAW，`RealWorldMapping` 可携带解码用的物理值域。编码、有效域与 OpenFOAM 重采样由上游决定。工具用固定 `32³` brick、均值降采样和原版均匀节点优化，将体块直接写入目标目录。后续 `VolumeSource` 可以打开 `new-dataset/volume.vvod`。建树的页池预算覆盖磁盘页缓存，峰值还包含全 XY 切片批次和节点表。[VVD 读取与建树](modules/cfd_batch/cfd-build-octree.cpp#L42) · [切片分批读取](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/src/core/datastructures/octree/volumeoctree.cpp#L827)

本机 WSL 用 `-DVRN_MODULE_OPENCL=OFF` 配置并验证了建树目标。原生 GPU 对照使用 Windows 发行的 `voreentool` 在同一台 RTX 3060 上运行，输出和配置见 [GPU 对照](../runs/README.md#与原版-voreen-的-gpu-对照)。
