# 在 USTC Overleaf 上配置 Codex 写论文

这套方案不需要把 Codex 安装到 USTC Overleaf 网页中。正确的工作方式是：

```text
Codex 在本机/服务器编辑论文目录
        ↓
olcli 负责认证、拉取、上传与在线编译
        ↓
USTC Overleaf（https://latex.ustc.edu.cn）保存与编译远程项目
```

因此，Codex 能直接读写本地 LaTeX 文件；`olcli` 负责把本地修改同步到 USTC Overleaf。

## 1. 一次性安装与认证

### 1.1 浏览器取得一次性 token

1. 在浏览器登录 USTC Overleaf：<https://latex.ustc.edu.cn>。
2. 打开 <https://latex.ustc.edu.cn/agent/setup>。
3. 复制页面显示的一次性 token。

不要发送账号密码。token 只用于服务器首次认证或刷新认证。

### 1.2 下载并安装 USTC `olcli`

在 Linux/macOS 服务器执行：

```bash
mkdir -p /tmp/olcli-ustc-setup
cd /tmp/olcli-ustc-setup
curl --noproxy '*' -sSL https://latex.ustc.edu.cn/agent/bundle.tar.gz -o bundle.tar.gz
tar xzf bundle.tar.gz
bash install.sh --token "粘贴一次性_TOKEN"
```

安装完成后，命令通常位于：

```text
~/.local/olcli-ustc/bin/olcli
```

如果新终端找不到 `olcli`，执行：

```bash
source ~/.bashrc
```

或者只为当前终端添加路径：

```bash
export PATH="$HOME/.local/olcli-ustc/bin:$PATH"
```

### 1.3 Node.js 版本问题

当前 USTC `olcli` 依赖 Node.js 20。若运行时看到 `ReferenceError: File is not defined` 或 `undici` 相关错误，通常说明系统还在使用 Node 18。

若已安装 `nvm`，可执行：

```bash
export NVM_DIR="$HOME/.nvm"
. "$NVM_DIR/nvm.sh" --no-use
nvm install 20
nvm alias default 20
nvm use --delete-prefix 20
node --version
```

随后重新运行认证：

```bash
olcli --timeout 60000 auth --token "新的_TOKEN" \
  --agent-url https://latex.ustc.edu.cn/agent/exchange
```

`60000` 表示 60 秒超时。USTC 服务偶尔响应较慢，建议在重要命令上保留该参数。

### 1.4 验证认证

```bash
olcli --timeout 60000 whoami
olcli --timeout 60000 list
olcli check
```

预期结果是能看到账号已认证和项目列表。凭据写入用户配置目录（例如 `~/.config/olcli-nodejs/config.json`），不要把 cookie、token 或该配置文件复制到论文仓库。

## 2. 建立论文工作区

建议以 `/home/wyx/paper` 为总目录，每篇论文一个独立子目录：

```text
/home/wyx/paper/
├── project-a/
├── project-b/
└── agentic-scivis-evidence-compiler/
```

目录名应使用稳定的英文短名，例如 `agentic-scivis-evidence-compiler`。远程 Overleaf 项目名可以使用完整论文标题，两者不必相同。

可在工作区根目录放置 `AGENTS.md`，告诉 Codex 论文结构、主文件、编译方式、引用规则及同步策略。例如：

```md
# Paper workspace instructions

- Each paper lives in its own directory.
- Edit `main.tex` and files under `sections/`; do not edit `.olcli.json`.
- Before pushing, run `olcli --timeout 60000 push --dry-run`.
- Keep bibliography entries in the project `.bib` file; never invent citation metadata.
```

Codex 会读取该文件，并在后续写作中遵守这些项目级规则。

## 3. 新建项目：网页创建一次，后续命令行管理

`olcli` 当前用于管理已有 USTC Overleaf 项目，不提供可靠的“新建远程项目”命令。推荐流程如下。

1. 在本地创建或准备 LaTeX 模板目录。
2. 将模板打成 zip；zip 内应直接包含 `main.tex`、`.bib`、`.sty` 等文件，而不要额外嵌套一层目录。
3. 在 USTC Overleaf 网页点击 **New Project** → **Upload Project**，上传 zip，并命名项目。
4. 从本地工作区拉取该远程项目，使 `olcli` 写入绑定信息。

```bash
cd /home/wyx/paper
olcli --timeout 60000 pull "远程项目完整名称" local-directory-name --force
cd local-directory-name
```

成功后目录中会出现 `.olcli.json`。它记录远程 `projectId`；不要删除、手动修改或提交其中的敏感扩展信息。

## 4. 让 Codex 写作的推荐流程

进入已绑定目录后，把写作任务直接交给 Codex。例如：

```text
请阅读 main.tex、sections/ 和 references.bib，
根据现有结构补写 Related Work；只使用可核验的 citation key，
完成后检查 LaTex 引用并同步到 Overleaf。
```

对一个结构化 ICLR 项目，推荐形态为：

```text
paper-name/
├── main.tex
├── references.bib
├── figures/
├── sections/
│   ├── introduction.tex
│   ├── related_work.tex
│   ├── method.tex
│   ├── experiments.tex
│   └── conclusion.tex
└── .olcli.json
```

在 `main.tex` 中用 `\input{sections/related_work}` 等方式组织子文件。这样 Codex 可以精准修改一个章节，降低误改整篇论文的风险。

## 5. 日常同步、编译与检查

在论文目录中运行以下命令。

### 拉取网页端修改

```bash
olcli --timeout 60000 pull
```

若远程版本需要覆盖本地未保存修改，才使用：

```bash
olcli --timeout 60000 pull --force
```

### 预览并上传本地修改

先预览：

```bash
olcli --timeout 60000 push --dry-run
```

确认待上传文件正确后再上传：

```bash
olcli --timeout 60000 push
```

### 双向同步

```bash
olcli --timeout 60000 sync
```

`sync` 会进行双向操作；当本地和网页端可能同时被编辑时，先用 `pull` 和 `push --dry-run` 分别检查通常更稳妥。若只希望避免删除远程文件，可使用：

```bash
olcli --timeout 60000 sync --no-delete
```

### 在线编译与下载 PDF

```bash
olcli --timeout 60000 pdf -o paper.pdf
```

也可以只触发远程编译：

```bash
olcli --timeout 60000 compile
```

为 arXiv 下载编译出的 `.bbl`：

```bash
olcli --timeout 60000 output bbl -o main.bbl
```

## 6. 一个完整的单次写作循环

```bash
cd /home/wyx/paper/agentic-scivis-evidence-compiler

# 1. 先获取远程最新内容
olcli --timeout 60000 pull

# 2. 让 Codex 修改 sections/related_work.tex、references.bib 等文件

# 3. 查看将要上传的差异
olcli --timeout 60000 push --dry-run

# 4. 上传到 USTC Overleaf
olcli --timeout 60000 push

# 5. 使用 USTC Overleaf 编译并取回 PDF
olcli --timeout 60000 pdf -o paper.pdf
```

如果网页端和 Codex 都可能修改同一个文件，应先 `pull`，完成本地编辑后再 `push`；不要在不检查的情况下使用 `pull --force`，它会覆盖本地文件。

## 7. 常见问题

### `olcli: command not found`

```bash
source ~/.bashrc
export PATH="$HOME/.local/olcli-ustc/bin:$PATH"
```

### 认证、`whoami` 或 `list` 超时

为命令加长超时：

```bash
olcli --timeout 60000 whoami
olcli --timeout 60000 list
```

如果 session 确实失效，重新在浏览器取得 token 后运行：

```bash
olcli --timeout 60000 auth --token "新的_TOKEN" \
  --agent-url https://latex.ustc.edu.cn/agent/exchange
```

### Node 18 下 `undici` / `File is not defined`

切换到 Node 20 后重新执行 `olcli`，参见第 1.3 节。

### 本地没有 `pdflatex`

这不影响 USTC Overleaf 编译。使用 `olcli pdf -o paper.pdf` 即可让远程服务编译并下载 PDF。

### 不确定上传会不会覆盖文件

始终先执行：

```bash
olcli --timeout 60000 push --dry-run
```

## 8. 安全与协作约定

- token、session cookie、`.olauth` 和用户级 `olcli` 配置都不应放进 Git、论文目录或聊天记录。
- `.olcli.json` 是项目绑定文件，应保留；它不是 LaTeX 正文。
- 每次大改前先 `pull`；每次上传前先 `push --dry-run`。
- 图表、PDF、压缩包等大型资源优先放在 `figures/` 或 `assets/`，避免把编译中间文件同步到远程。
- 把具体写作规则写进项目的 `AGENTS.md` 或 `README.md`，例如匿名投稿要求、主文件、术语表、引用风格和可修改目录。

## 9. Codex 相关说明

Codex 的职责是理解项目规则并编辑本地文件；`olcli` 的职责是访问 USTC Overleaf。两者配合即可形成稳定的论文工作流。Codex 对技能、指令文件和工具的支持由官方 OpenAI 文档维护；USTC Overleaf 的认证与同步细节则以 `olcli-ustc` 的 `SKILL.md` 和 USTC 站点当前说明为准。

