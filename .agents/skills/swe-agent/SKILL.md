---
name: swe-agent
description: Design, implement, or review minimalist agentic systems for software engineering. Use for an agent execution loop, its component boundaries, or single-agent and multi-agent workflows that follow the mini-SWE-agent design pattern and coding style.
---

# 极简 Agentic System 设计

把 `run(task)` 设计成可组合的执行单元。模型读取历史并提出动作，环境执行动作，Agent 将观测追加到历史并根据运行规则继续或退出。先沿一个真实入口把这条路径写清楚，让调用方拿到明确的退出状态与产物。

## 保留的设计约束

- 按变化的原因划分接口。`Model` 适配供应商协议、解析动作并格式化观测，`Environment` 承担执行和工作区状态，`Agent` 持有会话和生命周期。选用少量通用动作，用稳定的小型数据结构跨边界传递。
- 模型选择下一步，运行时代码执行预算、超时、审批和终止规则。提示词表达工作目标和方法。可恢复失败以观测反馈给模型，预期终止返回结构化状态，意外失败保留诊断信息并向调用方传播。
- 用同一份有序历史支撑反馈和轨迹。记录实际动作、观测和退出原因，为模型调用构造所需的上下文视图。文件等外部状态由执行环境管理，任务间交接可传产物与轨迹引用。
- 在入口用普通代码显式装配 Agent、Model 和 Environment。由知道任务依赖的工作流决定串联、并行或复核。多 Agent 场景沿用同样的运行契约，各次运行管理自己的上下文和局部限额。

## 编程风格

- 让入口、查询、执行、回写和退出可顺着调用链读完。用短函数、小协议和简单数据结构。场景差异优先放到独立入口或可替换的实现，共享需求稳定后再提炼接口。
- 优先复用项目已有的配置模型与工具。Python 代码用类型注解、内置泛型、`pathlib` 和 `pytest`。在项目需要配置化提示词或新增 CLI 时，可沿用 mini-SWE-agent 的 Jinja 与 Typer 写法。
- 让业务逻辑表明意图，注释解释隐含约束。仅在能提供恢复、转换或诊断的边界处理异常。验证沿正常入口进行，可注入确定性模型并用实际执行环境检查观测、退出与产物。

需要对照真实实现、阅读扩展示例或核对 mini-SWE-agent 的仓库约定时，打开 [mini-SWE-agent 源码案例](references/mini-swe-agent.md)。
