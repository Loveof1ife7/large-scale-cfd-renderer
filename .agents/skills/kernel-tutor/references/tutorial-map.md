# Triton 教程与可迁移能力

用于选择本课材料，不是强制全部读完的课程表。官方入口：[Triton Tutorials](https://triton-lang.org/main/getting-started/tutorials/)。下面基础链接于 2026-11-14 查阅；main 会更新，实际授课时以相关页面及用户版本为准。

## 如何借鉴教程

向量加法用小计算连接 program 映射、launch、参考检查与尺寸扫描；Softmax 从未融合表达式的访存代价解释融合；矩阵乘从分块推导指针与复用；LayerNorm 把反向计算和参数梯度归约纳入设计。借用这种推导方式，而不是复制章节和性能数字。

## 按当前问题选择材料

| 用户需要理解什么 | 官方入口 | 本课迁移目标 |
|---|---|---|
| program、offset、mask、launch 和计时 | [Vector Addition](https://triton-lang.org/main/getting-started/tutorials/01-vector-add.html) | 从一维分块迁移到 SiLU-Mul、其他逐元素计算 |
| 稳定归约和融合为何减少中间数据 | [Fused Softmax](https://triton-lang.org/main/getting-started/tutorials/02-fused-softmax.html) | 从逐元素进入行归约，随后学习 Norm / CE |
| 计算密集型分块、地址和缓存复用 | [Matrix Multiplication](https://triton-lang.org/main/getting-started/tutorials/03-matrix-multiplication.html) | 先独立 GEMM，再学习融合 MLP |
| 反向的工作划分和多阶段参数梯度归约 | [Layer Normalization](https://triton-lang.org/main/getting-started/tutorials/05-layer-norm.html) | 对比 RMSNorm 的输入梯度与共享参数梯度 |

高级材料从官方目录按目标选读：Low-Memory Dropout 对应存储与重计算；Fused Attention 对应注意力的分块与融合；Group GEMM 对应多个矩阵任务的调度；Persistent Matmul 对应持续工作的 program 与复用；Block Scaled Matrix Multiplication 对应低精度表示和硬件约束。进入这些专题时再打开正文核对适用设备和 API，不凭目录推断实现。

## 可调整的学习路线

```text
没有 kernel 基础：Vector Add → SiLU-Mul
基础归约：Softmax → RMSNorm → LayerNorm（对照）→ CE
计算密集：基础 GEMM → 融合 MLP → grouped / persistent GEMM
内存生命周期：CE + GEMM → Fused Linear CE
不规则并行：Embedding → scan / Sparsemax → MoE routing + grouped GEMM
分布式：CE → Vocab Parallel CE → 通信与计算协同
```

这些路线可以并行或截取；用户已经理解某一模式时不要要求从头复读。Liger 的位置只是典型例子，授课前确认实际仓库：

- `transformers/` 常提供模块包装；`ops/` 常包含求导接口和 kernel。
- `swiglu.py` 的 SiLU-Mul 与 `mlp.py` 的融合 GEMM 不是同一层次。
- `tiled_mlp.py` 可体现 checkpoint 与分块调度，不应默认把 `.apply()` 当成继承自 autograd。
- Sparsemax 的完整耗时可能包含外部排序；MoE 路由与矩阵乘应分别追踪。
- 单卡 MoE 分组计算不自动代表跨卡 expert parallel；跨卡语义需要找实际 collective 或通信 kernel。

## 选择实验时的提示

| 模式 | 只改变一个因素的实验 | 应关注的结果 |
|---|---|---|
| 逐元素 | 固定总元素数，改变行列比例或 tile | program 数量、尾部浪费、延迟 |
| 归约 | 改变归约长度，跨越 tile 边界 | 误差、寄存器压力、访存与延迟 |
| GEMM | 固定 shape，对比一组 tile 或调度 | 正确性、TFLOP/s、资源与复用证据 |
| gather / atomic | shape 不变，改变索引重复分布 | 热点、冲突、初始化及 backward 成本 |
| chunking | 改变 chunk 大小 | 全程耗时与峰值显存的关系 |
| collective | 改变卡数或每卡数据量 | 本地计算、通信与整体延迟 |

观察到曲线拐点后再检查生成代码或 profiler；不要提前把拐点命名为某个硬件瓶颈。
