# hanhai A100 集群使用指南

这份指南供你日常查阅：你在本地完成登录，之后可以自己运行命令，也可以让本地 Codex 通过 SSH 帮你操作集群。Codex 和 VPN 都运行在本地，代码和计算任务在 hanhai 上执行。

配置示例：本地 WSL 发行版为 `Ubuntu`，用户为 `YOUR_WSL_USER`；`ssh hanhai` 对应 `YOUR_HPC_USER@YOUR_HPC_LOGIN_HOST`，已确认远程主目录为 `/home/caiyouchenggroup/YOUR_HPC_USER`。

**命令在哪里运行？** 除明确标注的远程 tmux 和 SFTP 命令外，本文所有 Bash 命令都在本地 WSL 终端执行。登录后的 hanhai 终端是远程终端；可以另外打开一个本地 WSL 窗口运行 `ssh hanhai ...`。

**执行前替换什么？** `YOUR_PROJECT`、`YOUR_RUN`、`YOUR_JOB_ID` 分别代表你的实际项目目录名、结果目录名和作业编号。项目、脚本和日志路径都是示例，需要换成实际值；账户和主目录已确认。

目录：

1. [连接检查与恢复](#1-连接检查与恢复)
2. [查看远程文件与日志](#2-查看远程文件与日志)
3. [写入文件与上传代码](#3-写入文件与上传代码)
4. [执行远程命令](#4-执行远程命令)
5. [管理 Slurm 计算任务](#5-管理-slurm-计算任务)
6. [下载日志和计算结果](#6-下载日志和计算结果)
7. [大文件与目录续传](#7-大文件与目录续传)
8. [批量下载与进度记录](#8-批量下载与进度记录)
9. [结束连接与后续交接](#9-结束连接与后续交接)

## 1. 连接检查与恢复

开始工作时，先在本地检查是否已有可用连接：

```bash
ssh -O check hanhai
ssh -o BatchMode=yes -o ConnectTimeout=10 hanhai 'hostname; id -un; pwd'
```

第一条看到 `Master running (pid=...)`，说明本地主连接存在。第二条真正执行远程命令，成功返回主机名、用户和目录，才说明通道可用。之前返回过 `YOUR_HPC_LOGIN_NODE`、`YOUR_HPC_USER` 和 `/home/caiyouchenggroup/YOUR_HPC_USER`；以后登录节点名称可能变化。

`BatchMode=yes` 让检查命令在需要重新认证时直接报错，避免卡在输入提示；`ConnectTimeout=10` 限制建立连接的等待时间。

如果连接失效，自己在本地运行：

```bash
ssh hanhai
```

按提示输入密码，以及 Windows Edge 认证扩展中的动态验证码。第一次连接时还可能需要核对服务器主机指纹。登录完成后，另开本地窗口执行上面的检查。

手动登录窗口和 Codex 要使用同一个 WSL 发行版、Linux 用户和 SSH 配置。你的主连接会提供一个本地 socket，后续命令通过它打开独立通道，因此通常不需要再次输入验证码。

如果想保留远程交互式终端，登录后在 **远程 hanhai 终端**运行：

```bash
tmux new -As main
```

按 `Ctrl-b`，再按 `d` 分离会话；重新登录后运行同一命令可尝试恢复。tmux 保留远程终端，SSH 复用保留认证连接，tmux 不分配 GPU。

可以对 Codex 说：`$hanhai-cluster 检查连接是否可用。`

## 2. 查看远程文件与日志

先查看自己的远程主目录，确认项目在哪里：

```bash
ssh -o BatchMode=yes hanhai 'ls -la /home/caiyouchenggroup/YOUR_HPC_USER'
```

确认项目后，可以列文件、看脚本和查看最近的日志：

```bash
ssh -o BatchMode=yes hanhai 'ls -la /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT'
ssh -o BatchMode=yes hanhai 'cat /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/train.slurm'
ssh -o BatchMode=yes hanhai 'tail -n 100 /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.log'
```

`ls -la` 列目录，`cat` 读取整个文件，`tail -n 100` 只看最后 100 行，适合大日志。需要找报错时：

```bash
ssh -o BatchMode=yes hanhai "grep -nE 'Traceback|ERROR|RuntimeError|CUDA|NCCL' /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.err | tail -n 50"
```

实时观察新增日志：

```bash
ssh -o BatchMode=yes hanhai 'tail -f /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.log'
```

按 `Ctrl-c` 停止跟踪，只结束这次查看，不取消训练。

可以对 Codex 说：`$hanhai-cluster 查看指定日志最后 200 行，分析报错原因。`

## 3. 写入文件与上传代码

在本地修改代码后，把单个文件上传到远程项目：

```bash
scp -o BatchMode=yes ./train.py hanhai:/home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/train.py
```

`./train.py` 是本地当前目录下的文件，`hanhai:` 后面是远程路径。目标目录要先存在；上传会覆盖同名文件，需要保留旧版本时先备份或换一个文件名。

也可以通过 SSH 把本地配置写入远程文件：

```bash
ssh -o BatchMode=yes hanhai 'cat > /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/config.yaml' < ./config.yaml
```

这里本地读取 `./config.yaml`，远程接收内容并写入目标文件。写完后可以读回确认：

```bash
ssh -o BatchMode=yes hanhai 'cat /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/config.yaml'
```

可以对 Codex 说：`$hanhai-cluster 将本地修改的代码上传到指定远程项目，保留旧版本并核对上传结果。`

## 4. 执行远程命令

命令形式是 `ssh hanhai '远程命令'`。例如查看远程 Python 的位置和项目 Git 状态：

```bash
ssh -o BatchMode=yes hanhai 'command -v python; command -v python3'
ssh -o BatchMode=yes hanhai 'cd /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT && git status --short'
```

单引号中的命令在 hanhai 执行，输出返回本地。`cd ... && ...` 表示进入指定目录成功后，再执行下一条命令。

本地的 Python、依赖和目录不会自动出现在远程。运行项目之前，需要确认远程使用哪个环境，以及如何激活它；非交互式 SSH 不一定会自动激活你平时使用的环境。

普通环境查询可以直接执行。训练和其他 GPU 工作负载要使用 Slurm 分配的计算资源，具体方式见下一部分。

可以对 Codex 说：`$hanhai-cluster 检查这个远程项目的 Python 环境和依赖，准备运行方式。`

## 5. 管理 Slurm 计算任务

Slurm 负责排队和分配计算资源。先查看分区和自己的作业：

```bash
ssh -o BatchMode=yes hanhai 'sinfo'
ssh -o BatchMode=yes hanhai 'squeue -u YOUR_HPC_USER'
```

`sinfo` 查看分区及资源状态，`squeue` 查看正在排队或运行的作业。项目脚本需要填写实际分区、账户、GPU 数量、时限、环境和日志路径；这些参数目前尚未确定。

已有适用的 `train.slurm` 脚本时，从项目目录提交：

```bash
ssh -o BatchMode=yes hanhai 'cd /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT && sbatch train.slurm'
```

成功后会返回作业编号，记下来用于后续查询。提交成功表示任务已交给调度器，不代表已经开始或完成。

```bash
ssh -o BatchMode=yes hanhai 'sacct -j YOUR_JOB_ID --format=JobID,JobName,State,ExitCode,Elapsed'
```

该命令查看作业状态、退出码和运行时间；刚提交时记录可能还没出现，可以先查 `squeue`。作业的输出文件位置以脚本里的配置为准。

需要取消时，核对编号后执行：

```bash
ssh -o BatchMode=yes hanhai 'scancel YOUR_JOB_ID'
```

如果提交时连接中断、没有看到返回编号，先查询队列和日志，确认是否已经提交，再决定是否重试。

可以对 Codex 说：`$hanhai-cluster 检查指定作业脚本，提交后告诉我作业编号和当前状态。`

## 6. 下载日志和计算结果

下载单个日志到本地：

```bash
mkdir -p ./downloads
scp -o BatchMode=yes hanhai:/home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.log ./downloads/train.log
```

这次 `hanhai:` 在前面，表示从远程下载；最后的路径是本地保存位置。

多个文件或整个目录可以用 SFTP：

```bash
mkdir -p ./downloads
sftp -o BatchMode=yes hanhai
```

进入后，下面这些命令输入到 **`sftp>` 提示符**中：

```text
lpwd
pwd
lcd ./downloads
get /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.log train.log
get -R /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/results/YOUR_RUN
bye
```

`lpwd` 看本地目录，`pwd` 看远程目录，`lcd` 设置本地保存位置，`get` 下载文件，`get -R` 下载目录，`bye` 退出。

需要保存到 Windows 磁盘时，将本地目录换成你实际的 `YOUR_LOCAL_STAGE_DIR` 路径，并提前创建好。读取和下载文件不取消作业；运行中生成的日志或输出可能只是下载时的快照。

可以对 Codex 说：`$hanhai-cluster 将指定运行的日志和结果下载到本地目录。`

## 7. 大文件与目录续传

如果已经下载了一部分，连接中断后，可以在 SFTP 中继续下载。先用 `lcd` 切到原来的本地保存目录，再执行：

```text
reget /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/checkpoints/checkpoint.pth checkpoint.pth
reget -R /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/results/YOUR_RUN
```

`reget` 从本地文件已有长度的位置继续，`reget -R` 递归处理目录。它适合已写完、内容不再变化的 checkpoint 或结果，而且要求本地已有部分与远程文件一致。

文件被重写、截断，或还在不断写入时，使用普通 `get` 重新下载。`reget` 不会完整比较文件内容，也不是自动同步所有变化的工具。

下载完成后确认文件大小；需要确认 checkpoint 等重要文件完整时，可以让 Codex 比较本地与远程校验和。

可以对 Codex 说：`$hanhai-cluster 续传这个已完成的 checkpoint，下载后核对完整性。`

## 8. 批量下载与进度记录

要下载多个文件时，可以先把 SFTP 命令写进一个本地批处理文件。下面的例子下载日志和一个结果目录：

```bash
mkdir -p ./downloads ./sync_logs
cat > ./sync_logs/download.batch <<'SFTP'
lcd ./downloads
get /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.log train.log
get -R /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/results/YOUR_RUN
bye
SFTP
```

先替换批处理文件中的示例路径，再从同一个本地目录运行：

```bash
(
    set +e
    printf 'START %s\n' "$(date -Is)" >> ./sync_logs/status.txt
    sftp -o BatchMode=yes -o ConnectTimeout=10 -b ./sync_logs/download.batch hanhai > ./sync_logs/download.log 2>&1
    transfer_rc=$?
    printf 'END %s rc=%s\n' "$(date -Is)" "$transfer_rc" >> ./sync_logs/status.txt
    exit "$transfer_rc"
)
```

这个命令会保存三个文件：

| 文件 | 用途 |
| --- | --- |
| `sync_logs/download.batch` | 要下载什么 |
| `sync_logs/download.log` | 传输输出和错误详情 |
| `sync_logs/status.txt` | 开始、结束时间和退出码 |

另开本地终端查看记录：

```bash
cat ./sync_logs/status.txt
tail -n 80 ./sync_logs/download.log
```

`END ... rc=0` 表示本次批处理成功；非零值表示出现错误，需要查详细日志。只有 `START`、没有 `END` 时，尚不能判断已经完成。多个任务应使用不同的批处理文件和详细日志，方便区分进度。

可以对 Codex 说：`$hanhai-cluster 批量下载这些结果，每个任务保留日志，并报告退出码。`

## 9. 结束连接与后续交接

退出当前远程 shell 可以输入 `exit`；如果在 tmux 中，希望保留 shell，则用 `Ctrl-b` 后按 `d` 分离。

当前配置使用 `ControlPersist 8h`：结束初始会话后，SSH 主连接可以留在后台；没有客户端连接、连续空闲 8 小时后自动退出。因此退出登录窗口后，Codex 通常仍可复用连接；断网、WSL 重启或服务端断开可能使它提前失效。

要主动结束整条复用连接，在本地运行：

```bash
ssh -O exit hanhai
```

这会结束该主连接和承载的活动通道，下一次通常需要重新认证。它不会取消已经提交的 Slurm 作业；取消作业使用第 5 部分的 `scancel`。

新开 Codex 会话时，可以用这段话交接，再补充实际项目路径和当前任务：

```text
使用 $hanhai-cluster 操作瀚海 A100 集群。
本地 WSL 是 Ubuntu，Linux 用户是 YOUR_WSL_USER。
SSH 别名 hanhai 对应 YOUR_HPC_USER@YOUR_HPC_LOGIN_HOST。
远程主目录是 /home/caiyouchenggroup/YOUR_HPC_USER。
Codex 和 VPN 在本地运行，通过 SSH 传输代码、读写文件和执行命令。
我已手动登录，请先检查连接；失效时告诉我重新认证。
GPU 任务使用 Slurm。具体项目目录和任务见我接下来的说明。
```

需要首次配置或排查连接问题时，阅读 [连接配置与排障](references/setup.md)；技能的执行约定见 [SKILL.md](SKILL.md)。
