# 样式、排版与编辑参考

采用 WF3 默认风格、需要安排样本与性能，或进行局部修改时阅读。本参考保留可迁移的视觉决策，不固定科研任务的流程拓扑。查找方法图（meth）或实验图（exp）时，先按[素材索引](asset-index.md)选择相关示例。

## 已核对的默认样式

历史风格示例（仅参考构图、字体与配色，页面尺寸按 SKILL.md）：[A4 架构页](../assets/meth/a4-architecture-example.png)、[上图下数据页](../assets/exp/sample-performance-layout.png)。两页均使用 Times New Roman、9–10 pt 图内文字，并从经过无损设置导出的 PDF 渲染；架构页保留原生骨架，小图标复用已审计的 ImageGen 素材。数据页沿用已有样本及其原图中报告的指标，用于演示排版，不是新增实验结果。

[查看最终架构页](../assets/meth/wf3-final-architecture.png)。预览来自当前最终 PPT 第一页的实际 PDF 渲染；源 PPT 还含有结果页，本 Skill 的架构风格参考仅取第一页。该历史预览的 16:9 画布和 Arial 字体已被 SKILL.md 中的页面尺寸、Times New Roman 和 9–10 pt 要求替代；只沿用其构图思路、模块形式与克制配色。

尺寸以物理页面和 pt 为准。按 SKILL.md 的导出页面，宽 19.05 cm、高 33.87 cm 对应 720 × 1280.125984 CSS px，或 6858000 × 12193200 EMU；内容仍横向构图。Artifact Tool 的数值 `fontSize` 使用 CSS px；1 pt = 4/3 px，因此 9.5 pt 应写作约 12.667 px，不能直接传入 9.5 当作 px。

| 元素 | 默认参考值 | 使用方式 |
| --- | --- | --- |
| 画布 | 按 SKILL.md 的论文图页面约定 | 竖版页面承载横向内容，留白不影响字号设定 |
| 背景／文字 | `#FFFFFF`／`#26343B` | 保持清晰对比 |
| 路线色 | `#417B75`、`#496F95`、`#80628F` | 表达不同路线，不暗示性能排名 |
| 泳道底色 | `#F1F7F6`、`#F1F5F9`、`#F6F2F8` | 轻底色配同色系细边框 |
| 字体 | Times New Roman | 检查实际字体与嵌入；普通模块常规字重，贡献模块可加粗 |
| 模块标签 | 9–10 pt，默认 9.5 pt | 同时不能超过论文正文字号 |
| 图题／阶段题／图例 | 不超过论文正文，默认上限 10 pt | 用位置、字重和留白建立层级，不扩大字号 |
| 主箭头 | 约 1.5–2 pt | 使用原生箭头端点，实际缩放后保持清楚 |
| 次级路径 | 约 1–1.5 pt | 保留方向，与主干层次分明 |
| 模块框／泳道框 | 约 0.8–1 pt／0.5–0.75 pt | 外框比箭头轻 |
| 模块图框 | 统一尺寸与圆角 | 按横向内容宽度、9.5 pt 标签和内容比例确定 |
| 图框至标签 | 约 2–6 px | 标签靠近图像，不贴边、不相互重叠 |

参考数值用于建立比例关系。若插入论文后还要缩放，以最终字号重新检查；优先改变构图密度或插图占幅，同时满足 9–10 pt 模块名与正文字号上限。用户未提供正文字号时记录暂用 10 pt，不宣称已匹配某篇论文。

## AI 草稿到原生 PPT

1. 把准确流程、输入输出和贡献模块写成构图提示词，给 imagegen 的整图草稿明确横向构图、Times New Roman、9–10 pt 标签及对齐要求；竖版 PPT 导出尺寸不改变图的阅读方向。
2. 看草稿的整体美观与重点是否成立，核对文字和箭头；修正 AI 草稿的错字和流程错误，不将其作为科学内容来源。
3. 按草稿的结构、比例和配色在 PPT 中重绘。文字、框线、泳道和箭头仍为原生对象；复杂小图标另行逐张生成或复用。
4. 对照草稿检查最终 PPT：保留有效视觉设计，并以准确流程、原生可编辑性和字号要求修正草稿中的不足。

突出贡献模块时，选用少量重点色、略强的边框或加粗模块名，其他模块适度减弱。不能依靠超过正文大小的字体，也不要把整条背景泳道当作唯一贡献标识。

## 架构页的布局决策

- 确定主流程后，再把方法内部步骤嵌入对应阶段。共享制造、评估等步骤只在确实共享时合并。
- 每个泳道按相同方向阅读，同行模块和箭头中心对齐；同列模块尽量对齐。不同方法不必强凑相同模块数。
- 先留出分叉和汇合区域，再放模块，避免把多根箭头挤进一个狭窄缝隙。
- 回路沿画布外围走，保持可见的边距；起点、终点和返回方向要能单独读懂。
- 一个模块难以用清楚的小图表达时，用简洁原生符号或短标签即可。不要在小框内塞入完整多面板图。
- 用户提供的真实图像、语义配色和图例优先。不同路线沿用一致的颜色映射，但不为统一颜色而重绘已有数据图。

## 样本与性能的纵向配对

```text
       样本 A                    样本 B
 ┌─────────────────┐      ┌─────────────────┐
 │ 已有可视化样本 A │      │ 已有可视化样本 B │
 └─────────────────┘      └─────────────────┘
 ┌─────────────────┐      ┌─────────────────┐
 │ A 的性能图／指标 │      │ B 的性能图／指标 │
 └─────────────────┘      └─────────────────┘
```

这些框表示排版区域，不要求把数据区画成卡片。优先平整、留白充分的图面。

- 从完整内容宽度划分等宽列，统一上下两个区域的顶边和高度。上方图像居中，保留其原始比例；下方按数据图实际宽高容纳。
- 下方是数据图时，放置代码导出的图元素材；图题和能分离的文字使用 PPT 原生文本，不重复烘焙进素材。少量数值可用原生文字呈现，保留必要单位和比较对象。
- 不把“上图下数据”简化成只有图片加名称。下方应能读到该样本的性能证据。
- 样本编号和数据版本先匹配，再做视觉对齐。没有精确配对关系时，明确标注其真实统计范围或报告缺项。
- 允许仅裁剪已确认的外部白边；如果裁剪会损失坐标轴或色条，调整版面。不能通过非等比例缩放把所有图强行压成同一形状。
- 素材本身存在字体过小、色条缺失等问题时，说明需要源图改进，并继续处理可以完成的排版；不擅自重绘数据。

## 概念图标提示词示例

通用小图标优先用 imagegen，按当前任务改写；每次处理一个图标。OpenAI、DeepSeek 等专用标识走官方素材搜索，不使用以下提示词生成其替代品。

```text
Use case: scientific-educational
Asset type: a small concept icon inside an editable PowerPoint architecture figure
Primary request: represent [one module and its distinctive output]
Style/medium: clean scientific illustration, consistent with the supplied reference
Composition/framing: one compact centered concept; complete silhouette; enough margin for PPT placement
Color palette: [the module's semantic color], restrained neutral shading
Text: no labels; labels will be editable PowerPoint text
Constraints: readable at the final small display size; coherent geometry; no fragments, ghosting, detached lines, or watermark
Background: [transparent, or white when the module background is white]
```

图内概念性曲线不能承载实验结论。需要真实曲线或指标时直接使用已有科学素材。

## 局部编辑与导出要点

- 图片替换优先按导出后真实存在的对象名或 ID 定位。有些工具不会保留图片命名，此时通过当前页面、位置和媒体关系确认目标。若一个媒体文件被多个位置引用，先检查关系：只修改一个位置时应新增媒体并更新该位置的引用，避免全局替换。
- 普通替图保留对象尺寸和裁剪；新图宽高不同导致主体被裁断时，只调整目标图片的容纳／裁剪，并检查结果。
- 需要保护其他用户编辑时，比较目标范围之外的 XML/关系和页面视觉；采用直接内容比较，不需要额外的包哈希审计。
- 新建 PPT 复用当前 Presentations 的原生对象 API；局部编辑已存在的 PPT 时，选择能保留现有内容的最小操作。
- 先保存最终 PPT，再通过实际 PPT 渲染器导出 PDF；用当前运行时的 PDF 渲染工具生成检查图。检查图不能充当最终 PDF 的页面来源。
- LibreOffice 的 PDF 导出过滤器使用 `impress_pdf_Export`，设置 `UseLosslessCompression=true`、`ReduceImageResolution=false`，不导出备注页。核对 PDF 中字体已嵌入、原生文字可提取、箭头仍为矢量，嵌入图片保持源像素尺寸并使用无损编码。无损导出不能恢复源图已经丢失的细节。
- 不要求数据图片变成可编辑曲线。可编辑要求针对架构骨架和新加的文字／指标表；已有科学图保持其证据内容。

## 适用示例

- “根据模块说明画两条并行路线的架构图，带共享输入和反馈回路，导出 PPT/PDF”：创建原生骨架，按需配概念图标。
- “把这些结构样本和性能图排成两列，上图下数据”：只排版输入素材，确认每列数据对应同一个样本。
- “只换最后一个模块的图标，不动我改过的文字和箭头”：检查当前 PPT，执行局部替换并对照前后页面。
- “重新渲染 STEP 模型”或“根据 CSV 绘制误差曲线”：路由到对应渲染／科学绘图 skill；有 PPT 排版需求时再使用本 Skill。

## 工具与依赖

用户允许安装有助于绘制 PPT 的库。先检查当前运行时，复用已经可用的工具；缺失时只按需安装到项目环境，不把第三方库或 `node_modules` 复制进 Skill，也不修改插件随附依赖。

| 工具或库 | 用途 |
| --- | --- |
| `@oai/artifact-tool` | 按当前 Presentations skill 创建和检查原生 PPT 对象 |
| 内置 `imagegen` | 构图草稿、通用小图标；无需额外 Python 图像 API 库 |
| Web 搜索与官方素材下载 | 获取 OpenAI、DeepSeek 等专用图标及来源链接 |
| Python 标准库 `zipfile`、`xml.etree`、`pathlib` | 检查 PPT 包、定位媒体关系、窄范围编辑 |
| `pypdf` | 导出助手检查 PDF 可读性，并检查字体、文字和图像对象 |
| `Pillow` | 检查素材尺寸、透明通道及像素；不替代 imagegen 重绘图像 |
| 随附 LibreOffice、Poppler | PPT 转 PDF，PDF 渲染与逐页检查 |

当前验证环境已有上述绘制、图片与 PDF 库。运行时路径由当前环境解析，不在 Skill 中固定插件版本。缺少 `pypdf` 或 `Pillow` 时可在独立项目虚拟环境安装缺少的包；已有依赖可用时无需重复安装。PPT 创建继续使用 Presentations 所支持的引擎，不额外引入一套生成框架。

无损 PDF 导出：

```bash
python /path/to/ppt-figure-drawing/scripts/export_pdf.py figure.pptx \
  --soffice /absolute/path/to/bundled/soffice \
  --font-dir /directory/containing/Times-New-Roman
```

macOS 当前已验证的字体目录是 `/System/Library/Fonts/Supplemental`。其他环境传入实际目录，可重复 `--font-dir`；不要下载来源不明的字体。助手使用临时字体配置和独立 LibreOffice profile，在 PDF 可读后替换目标；已有 PDF 默认保留，明确需要更新时加 `--overwrite`。

助手打印实际 PDF 字体列表。必须核对它包含真实使用的 Times New Roman，而非仅看 PPT 声明；本次验证发现未显式传入字体目录时，随附 LibreOffice 会回退为 Liberation Serif。之后仍需按正文上限检查字号、检查实际嵌入和无损图像，并渲染检查，助手本身不代替视觉验收。

## 参考来源与提炼边界

- 用户迭代记录：`/Users/andyng/Documents/scc-interact/reports/WF3架构图PPT_提示词与迭代过程_20260908.md`。
- 视觉依据：`/Users/andyng/Documents/scc-interact/WF3_子图A_横向主流程_三路线融合.pptx` 的当前第一张幻灯片；2026-09-11 重新导出 PDF 并检查后的预览已保存在本 Skill 中。
- 图标审计依据：`/Users/andyng/Documents/scc-interact/.codex/wf3-horizontal/assets/visual_audit.md`。
- `scientific-figure-making` 的 `references/design-theory.md` 与 `references/common-patterns.md`：只提炼配色一致性、留白、实际尺寸可读性和矢量导出原则；字体按用户要求使用 Times New Roman，不继承其无衬线默认值、坐标轴调整或数据渲染流程。
- 用户在 2026-09-11 确认通用 Skill，并补充数据展示优先“上图下数据”。因此旧 WF3 结果页的左右配对方式不作为数据布局默认值。
- 同日用户新增八项绘制原则：美观、模块清晰并突出自有模块、明确输入输出、对称对齐、新罗马字体、AI 草稿后用 PPT 重绘且采用 A4 和 9–10 pt 模块名、图内字号不超过正文，以及高质量无损 PDF。这些要求优先于历史 WF3 样式。
- 同日补充图标来源偏好：通用小图标建议 imagegen；OpenAI、DeepSeek 等专用图标建议联网搜索，优先官方原始素材。

以上本地路径用于追溯来源；常规使用依赖本文件和随附预览，无需能访问原 WF3 项目。WF3 术语、三条路线、四个子模块和具体仿真输出仅属于历史案例。

- 2026-09-16 用户更新：论文架构图的页面尺寸与横向内容分开处理；旧 A4 默认由 SKILL.md 的导出尺寸约定替代。数据图改为代码生成素材，精简导出文字，图题和可分离标签留给 PPT 编辑。
