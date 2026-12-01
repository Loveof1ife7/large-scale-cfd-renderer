# mini-SWE-agent 源码案例

`mini-swe-agent/` 收录 v2.4.6 本地提交 `04d809ceab9df28f9adaed044884180159172930` 的代表性原始文件，保留仓库路径。源码快照供阅读和设计对照，完整运行环境见上游仓库。 [上游项目](https://github.com/SWE-agent/mini-swe-agent) · [MIT 许可证](mini-swe-agent/LICENSE.md)

## 沿一次运行阅读

| 关心的问题 | 从这里读 |
| --- | --- |
| 如何组装一个用例 | `hello_world.py` 直接构造组件。`mini.py` 合并配置与 CLI 参数后选择实现。 [最小入口](mini-swe-agent/src/minisweagent/run/hello_world.py) · [CLI 入口](mini-swe-agent/src/minisweagent/run/mini.py) |
| 循环依赖哪些接口 | `Protocol` 描述三类组件。`DefaultAgent.step` 直接组合 `query` 和 `execute_actions`，`run` 处理退出和保存。 [接口定义](mini-swe-agent/src/minisweagent/__init__.py) · [主循环](mini-swe-agent/src/minisweagent/agents/default.py) · [控制流异常](mini-swe-agent/src/minisweagent/exceptions.py) |
| 模型格式在哪里转换 | LiteLLM 原生工具调用和文本解析都生成 `extra.actions`，各自把输出格式化成模型接受的观测消息。 [工具调用模型](mini-swe-agent/src/minisweagent/models/litellm_model.py) · [工具调用实现](mini-swe-agent/src/minisweagent/models/utils/actions_toolcall.py) · [文本模型](mini-swe-agent/src/minisweagent/models/litellm_textbased_model.py) · [文本解析实现](mini-swe-agent/src/minisweagent/models/utils/actions_text.py) |
| 同一个动作在哪里运行 | 本地和容器都接收 `command`，返回输出和退出码。 [本地执行](mini-swe-agent/src/minisweagent/environments/local.py) · [Docker 执行](mini-swe-agent/src/minisweagent/environments/docker.py) |
| 提示词与观测模板如何组织 | YAML 分开存放任务提示、执行环境参数、观测模板和纠错模板。 [工具调用配置](mini-swe-agent/src/minisweagent/config/mini.yaml) · [最小入口配置](mini-swe-agent/src/minisweagent/config/default.yaml) |
| 确认与调度加在哪一层 | `InteractiveAgent` 加入人工输入和命令确认。SWE-bench 在 `process_instance` 装配单次运行，在入口并行调度实例，用小型子类报告进度。 [交互 Agent](mini-swe-agent/src/minisweagent/agents/interactive.py) · [批量入口](mini-swe-agent/src/minisweagent/run/benchmarks/swebench.py) · [进度扩展](mini-swe-agent/src/minisweagent/run/benchmarks/utils/common.py) |
| 如何验证外部行为 | 测试注入返回预设动作的模型，配合真实本地环境验证提交、限额、超时与格式纠错。 [确定性模型](mini-swe-agent/src/minisweagent/models/test_models.py) · [Agent 测试](mini-swe-agent/tests/agents/test_default.py) |

## 值得对照的实现细节

- `LitellmModel` 发送历史前移除 `extra`，观测仍在 `extra.raw_output` 保留原始命令输出。`mini.yaml` 对长输出渲染首尾片段。轨迹与模型输入共用消息历史，具体视图由适配器和模板决定。
- `LocalEnvironment` 在命令返回成功且输出首个非空行是提交标记时抛出 `Submitted`，其余输出成为 `submission`。`DefaultAgent` 以 `role="exit"` 结束运行。任务间的验收和复核可以根据结果在外层表达。
- 批量入口为独立任务分别构造环境和 Agent，并为每个实例写轨迹。任务之间存在依赖时，可以沿用这一运行边界，由协调代码传交接所需的结果和产物。

## 仓库编码约定

使用 Python 3.10+ 类型标注、内置泛型和 `pathlib`。Typer 定义 CLI，Jinja 渲染提示词和观测。优先直接传表达式，注释集中解释难点。Ruff 的格式化目标行宽为 120，使用四空格缩进和双引号。 [仓库约定](mini-swe-agent/AGENTS.md) · [项目配置](mini-swe-agent/pyproject.toml)

`AGENTS.md` 写的是 `dataclass`。v2.4.6 的 Agent、Model 和 Environment 配置实际使用 Pydantic `BaseModel`，构造时校验，保存时使用 `model_dump()`。 [AgentConfig 实现](mini-swe-agent/src/minisweagent/agents/default.py)

测试使用 `pytest`，关注完整行为与失败路径。仓库约定在明确要求时使用 mock 或 patch，参数化测试的字段名用元组、用例用列表。 [测试风格](mini-swe-agent/AGENTS.md)
