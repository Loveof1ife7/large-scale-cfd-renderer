# CFD 体绘制填空练习

从 `32³` 的叶块开始，逐步填出一条外存体绘制流程。只在 [algorithms.cpp](algorithms.cpp) 中完成题目，就能先把注意力放在算法上。[workflow.hpp](workflow.hpp) 定义数据与类的接口，[workflow.cpp](workflow.cpp) 编排建树和渲染。

## 第 1 题 · 编码一个叶块

从 [encode_leaf()](algorithms.cpp#L7) 开始。`RawBrick` 已经装好 `32³` 个原始体素，按 X 最快排列。每个体素有速度和有效标记。`SpeedRange` 给出整个数据集的有效值域。`Brick` 用两个 `uint16` 字段存速度编码和覆盖率。

你的函数要处理全空块、有意义的零速度、有效速度的量化、常量值域和无效边界。验收使用内存里的小测试数据。[第 1 题验收](check_leaf.cpp#L16)

从仓库根目录运行下面两条命令。第一条编译并链接练习。第二条运行叶块验收，填题前预期报 `TODO(1) encode_leaf`。

```bash
make exercise
make check-leaf
```

## 后续题目

| 题目 | 你实现的算法 | 编排提供的上下文 |
|---|---|---|
| 2 | `reduce_child()` | 逐个取出子块，填入父块的相应八分体 |
| 3 | `root_region()`、`child_region()` | 构建从根向下展开，递归返回时聚合父块 |
| 4 | `find_node()` | 给定采样位置和目标层级，沿节点表查询 |
| 5 | `sample_brick()` | 给定命中的体块及区域，读取最近体素 |
| 6 | `composite_sample()` | 用一次采样更新累计 RGBA |
| 7 | `trace_ray()` | 推进到射线结束或缺块，外层负责收集请求和开始下一轮 |

建树流程通过 `GridSource` 和 `BrickStore` 读取区域、读取子块和保存新块。渲染流程接收已初始化的射线，通过 `BrickCache` 查驻留块和处理请求。练习的两个流程使用这些接口，当前验收直接调用叶块函数。需要对照实现细节时，可读已有 CPU 原型的 [架构与源码入口](../docs/architecture.md)。
