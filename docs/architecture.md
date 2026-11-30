# 模块与调用链

`prepare` 跨分区读取网格和单元速度，在统一规则网格上采样，再把记录按叶块分桶。C++ 建树从磁盘桶直接生成最细层体块。`render` 按需把磁盘页装入 RAM，再把体块传到显存，持续推进每个像素的射线直到完成。

## 模块边界

| 职责 | 处理的数据 | 入口 |
|---|---|---|
| 命令入口 | 解析输入、相机、步长和缓存限额。Linux 下 `prepare` 调用带 VTK 的 Python 解释器 | [main.cpp](../main.cpp) |
| 逐分区采样 | 每次读取一个分区的 `polyMesh + U`，限制探测瓦片大小。磁盘桶累积样本 | [prepare.py](../prepare.py) |
| 建树与持久化 | 归并一个桶，编码最细层体块。读取子块，构建父块，并发布节点表 | [spool.cpp](../spool.cpp) · [build.cpp](../build.cpp) |
| 渲染编排 | 生成正交射线，处理缺块请求，填入缓存槽，确认完成后输出图像 | [render.cpp](../render.cpp) |
| 射线积分 | 按位置和目标层级查树，采样体块和合成颜色。CPU 与 CUDA 共用函数 | [raycast.hpp](../raycast.hpp) |
| CUDA 调用 | 持久保存射线、节点和显存槽，批量更新驻留表，回读去重后的缺块 ID | [gpu.cu](../gpu.cu) |

## 数据接口

| 数据 | 契约 |
|---|---|
| `Grid` | 三轴尺寸、正物理间距、第一个体素中心。默认速度单位为 `m/s`，位置单位为 `m` |
| 临时桶 | `leaf/<id/1024>/<id>.bin`。每条记录是小端 `uint16` 体素序号和 `float32` 物理速度，共 6 字节。体块号和体素号都按 X 最快排列 |
| `index.bin` | 版本 2 文件头记录网格、根边长、全局有效速度值域和数量。每个节点有首个子节点编号、体块 ID、有效速度编码最小值和最大值，共 12 字节。子节点在表中连续出现 |
| `bricks.bin` | 顺序写出的 `32³` 体块，速度和覆盖各占 `uint16`，每块 128 KiB。页从连续一组块读取，最后一页允许更短 |
| 射线状态 | 以块索引空间的位置和物理距离推进。GPU 常驻 `t`、步序号与累计 RGBA，缺块时原位暂停 |

空间位置由八叉树遍历决定。`brick_id × 128 KiB` 是文件地址。RAM 页编号和页内位置由当次页粒度计算，操作系统可能继续缓存页内容。GPU 槽号随换入和淘汰改变。当前格式使用小端 IEEE float32 和固定 C++ 结构体布局，读取兼容旧版 8 字节节点索引。 [格式定义](../volume.hpp) · [节点与射线](../raycast.hpp)

## 两条调用链

```text
prepare
  → select_partitions / derive_grid
  → sample_partition → sample_tile → BrickSpool.write
  → build-spool → SpoolInput::find_range
  → Builder::build_node
      → SpoolInput::read_leaf → build_leaf → append
      → build_parent → 读子块、覆盖加权降采样 → append
  → 关闭体块文件，发布 index.bin

render
  → read_index → initialize_rays → 创建页缓存和显存槽
  → render_octree 循环
      → GpuRaycaster::trace → trace_ray
          → find_node → 块内取样 → composite
          → 缺块时保存进度并标记 brick_id
      → 回读 unfinished 与去重后的请求
      → service_requests → 按页归组 → PageCache::get
          → 页缺失时读盘 → 将请求块批量复制到槽 → 更新驻留表
  → 所有射线完成且请求清空 → write_image
```

建树阶段只持有有限的探测瓦片、局部合并记录和少量体块，常驻的结构开销来自桶索引和节点表。渲染阶段的页缓存上限是 `RAM_PAGES × page_bricks × 128 KiB`，显存槽上限是 `BRICK_SLOTS × 128 KiB`。设备还持有索引、射线状态与请求缓冲。显存驻留表只上传本轮变化项，每项 12 字节。[CUDA 缓冲与更新](../gpu.cu)

## Voreen 源码对应

| 抽取的机制 | 原版入口 |
|---|---|
| 磁盘体块与父块 | [VolumeOctree::buildOctreeIteratively()](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/src/core/datastructures/octree/volumeoctree.cpp#L700) · [父层聚合](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/src/core/datastructures/octree/volumeoctree.cpp#L1719) |
| 按页读磁盘 | [OctreeBrickPoolManagerDisk::getBrick()](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/src/core/datastructures/octree/octreebrickpoolmanagerdisk.cpp#L279) · [整页读入](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/src/core/datastructures/octree/octreebrickpoolmanagerdisk.cpp#L537) |
| 查树与体绘制 | [getNodeAtSamplePos()](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/modules/opencl/cl/octree_config.cl#L461) · [DVR 合成](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/modules/opencl/cl/octree_dvr.cl#L52) |
| 缺块、上传和续跑 | [DVR 缺块暂停](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/modules/opencl/cl/octree_dvr.cl#L32) · [原版上传路径](https://github.com/voreen-project/voreen/blob/bf30d9ce04111c3bc96654916fa2eacebf1145b3/voreen/modules/opencl/processors/singleoctreeraycastercl.cpp#L1722) |
