# 日常操作参考

按当前任务阅读相关小节。除明确标注的 SFTP 提示符命令外，下面的 Bash 示例都从本地 WSL 执行。示例中的 `YOUR_PROJECT`、`YOUR_RUN`、`YOUR_JOB_ID` 必须替换；项目、日志、脚本和结果路径要先确认存在。

## 1. 项目路径、文件与日志

只有主目录已经确认，可先查找用户指定的项目：

```bash
ssh -o BatchMode=yes hanhai 'ls -la /home/caiyouchenggroup/YOUR_HPC_USER'
ssh -o BatchMode=yes hanhai 'ls -la /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT'
ssh -o BatchMode=yes hanhai 'cat /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/train.slurm'
ssh -o BatchMode=yes hanhai 'tail -n 100 /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.log'
```

需要搜索错误时先检查远程是否有 `rg`；没有时可用 `grep`：

```bash
ssh -o BatchMode=yes hanhai "grep -nE 'Traceback|ERROR|RuntimeError|CUDA|NCCL' /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.err | tail -n 50"
```

用户手动持续跟踪日志可使用 `ssh -o BatchMode=yes hanhai 'tail -f /absolute/log/path'`，按 `Ctrl-c` 结束；Codex 查状态通常读取有界日志片段即可。

## 2. 写入文件与上传代码

先核对目标目录和是否覆盖已有文件，按当前任务保留必要备份或使用新文件名：

```bash
scp -o BatchMode=yes ./train.py hanhai:/home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/train.py
ssh -o BatchMode=yes hanhai 'cat > /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/config.yaml' < ./config.yaml
```

第二个例子的输入重定向由本地 shell 读取本地文件，`cat > ...` 由远程 shell 执行。命令及路径中的动态值需要按其经过的 shell 层级正确引用，不直接拼接未转义文本。上传或写入后检查目标内容；不要在同步代码时删除无关远程文件。

## 3. 执行命令与远程环境

```bash
ssh -o BatchMode=yes hanhai 'cd /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT && git status --short'
```

远程 Python、依赖和环境激活方式需查询实际项目，不使用本地路径或臆造环境名。非交互式 SSH 可能不自动激活用户的交互式环境。GPU 代码通过调度器分配的资源运行，参考下一节。

## 4. Slurm 提交与运行

已确认 hanhai 有 `squeue`、`sbatch`、`sacct`、`scancel` 和 `srun`。按需查询实际分区和当前作业：

```bash
ssh -o BatchMode=yes hanhai 'sinfo'
ssh -o BatchMode=yes hanhai 'squeue -u YOUR_HPC_USER'
```

编写或复用项目作业脚本前，核对分区、账户、GPU 数量、时限、依赖环境和输出路径。不要从 A100 型号推断资源参数。

```bash
ssh -o BatchMode=yes hanhai 'cd /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT && sbatch train.slurm'
ssh -o BatchMode=yes hanhai 'sacct -j YOUR_JOB_ID --format=JobID,JobName,State,ExitCode,Elapsed'
```

提交后记录返回的作业 ID，检查队列状态和脚本中指定的日志。刚提交时会计记录可能尚未出现，可先查询 `squeue`。通信中断导致提交结果不明时，先核对队列和日志，避免重复提交。

用户要求取消对应作业时，确认其 ID 再执行：

```bash
ssh -o BatchMode=yes hanhai 'scancel YOUR_JOB_ID'
```

## 5. 单文件与目录下载

```bash
mkdir -p ./downloads
scp -o BatchMode=yes hanhai:/home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.log ./downloads/train.log
sftp -o BatchMode=yes hanhai
```

下面输入到 **SFTP 提示符**中：

```text
lpwd
pwd
lcd ./downloads
get /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.log train.log
get -R /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/results/YOUR_RUN
bye
```

`lcd` 设置本地目录。下载到 Windows 时使用实际存在的 `YOUR_LOCAL_STAGE_DIR` 目录。下载结果仅读取远程文件，不修改或重启训练任务。

## 6. 稳定文件续传

以下命令输入到 SFTP 提示符中，先确认本地下载目录：

```text
reget /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/checkpoints/checkpoint.pth checkpoint.pth
reget -R /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/results/YOUR_RUN
```

`reget` 从本地文件长度处继续，假定已有部分与远程一致。仅对已写完且不再变化的文件使用；重写、截断或仍在写入的文件用普通 `get` 重新下载。日志和进行中的输出可能只是传输时的快照。

SCP/SFTP 为常用流程；已确认远程也有 `rsync`，可在具体需求适合时使用，不因旧的选项冲突把 rsync 视为不可用。不要引入无关删除或任务重启操作。

## 7. 批量下载与退出码

批量传输时先明确远程文件清单及本地目录，生成批处理文件；以下路径仍需替换：

```bash
mkdir -p ./downloads ./sync_logs
cat > ./sync_logs/download.batch <<'SFTP'
lcd ./downloads
get /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/logs/train.log train.log
get -R /home/caiyouchenggroup/YOUR_HPC_USER/YOUR_PROJECT/results/YOUR_RUN
bye
SFTP
```

从上述目录运行，记录开始、结束和真实退出码：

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

`rc=0` 表示批处理成功；失败时查看详细日志，先查连接和路径，再按具体原因修复。没有 `END` 标记时不要报告下载完成。

```bash
cat ./sync_logs/status.txt
tail -n 80 ./sync_logs/download.log
```

传输后确认本地文件及退出码。大 checkpoint 或其他要求内容完整的产物可按需核对大小或校验和；不要仅凭文件名存在报告完整下载。
