---
name: hanhai-cluster
description: Operate the hanhai (瀚海) A100 cluster from local Linux/WSL through an authenticated SSH multiplexed connection. Use for hanhai connection setup or recovery, remote file and code operations, Slurm jobs, and result transfers.
---

# hanhai 集群操作

从本地通过 SSH 完成用户要求的集群任务，交付实际命令结果、文件修改或作业状态。

## 当前环境

以下为配置示例。请以本机 SSH 配置和集群文档为准。

| 项目 | 值 |
| --- | --- |
| 本地 WSL / 用户 | `Ubuntu`（Ubuntu 24.04）/ `YOUR_WSL_USER` |
| 本地 SSH 配置 | `/home/YOUR_WSL_USER/.ssh/config` |
| SSH 别名 / 地址 | `hanhai` / `YOUR_HPC_USER@YOUR_HPC_LOGIN_HOST:22` |
| 远程主目录 | `/home/caiyouchenggroup/YOUR_HPC_USER` |
| 当时登录节点 | `YOUR_HPC_LOGIN_NODE` |

远程项目目录、GPU 分区、作业账户和资源参数尚未确定。不要将示例路径视为实际路径。

## 操作约束

- Codex、模型代理网关和 VPN 仅在本地运行；不得在 hanhai 安装、配置或运行这些服务，也不得配置其远程代理或代理转发。
- 用户在同一个本地 WSL 发行版和 Linux 用户下手动完成密码与验证码认证，Codex 复用连接。验证码来自 Windows Edge 扩展；本工作流不读取扩展、不导出认证密钥、不保存密码或 OTP。
- 在本地 Linux/WSL shell 直接运行 `ssh`、`scp` 和 `sftp`。远程命令置于 SSH 参数内；不要把本地路径或依赖当作远程路径或依赖。
- GPU 工作负载在调度器分配的计算资源上运行。tmux 只保留远程 shell，不分配计算资源。
- 读写文件、上传代码、提交或取消作业按用户当前任务及已有授权执行。技能触发本身不授权额外操作，也不要求重复确认已有授权。
- 下载结果不干扰运行中的作业。保留无关文件；续传只用于内容不变、与本地已有部分一致的文件。

## 执行流程

1. 在开始远程工作或出现连接错误时，检查本地复用连接，再执行实际远程命令：

   ```bash
   ssh -O check hanhai
   ssh -o BatchMode=yes -o ConnectTimeout=10 hanhai 'hostname; id -un; pwd'
   ```

   socket 存在不代表远程通道一定可用。主机名可能变化，核对实际账户和路径；不要因节点名称变化而自行改账户。

2. 无可复用连接时，先检查本地用户、有效 SSH 配置及网络。需要交互认证时，告知用户在同一 WSL 环境执行 `ssh hanhai`；停止依赖认证的远程操作，等待用户登录。不要循环重试、索取验证码或改为收集密码。配置和错误分类见 [连接配置与排障](references/setup.md)。

3. 连接有效后，直接推进当前任务。自动化远程调用使用 `BatchMode=yes`；需要快速识别连接失败时加 `ConnectTimeout=10`。确认实际项目路径、脚本、远程依赖和必要资源，使用绝对远程路径，执行前替换所有示例占位符。

4. 根据任务，仅阅读 [日常操作参考](references/operations.md) 的相关小节：文件与日志、写入与上传、远程执行、Slurm、下载、续传或批量传输。单纯查状态不要提交或重启任务；用户已要求执行的工作按既有授权完成。

5. 根据结果验证：写入或上传后核对目标内容；提交后记录作业 ID 并查询状态；传输后检查退出码和本地文件，必要时核对大小或校验和。连接中断时先查任务状态，尤其提交命令无响应时，不盲目再次提交。

6. 汇报完成内容、关键路径、作业 ID/状态和验证结果。任务提交成功不等于任务运行完成；遇到认证失效或具体阻碍，说明需要恢复的条件。除非用户要求关闭，不主动执行 `ssh -O exit hanhai`。

## 按需参考

- [连接配置与排障](references/setup.md)：首次配置、认证失效、WSL 用户不一致、主机密钥错误、tmux 与 SSH 保留时间。
- [日常操作参考](references/operations.md)：远程读写和执行、Slurm、SCP/SFTP、稳定文件续传、批处理进度及退出码。

供用户阅读的九部分使用指南见 [USER_GUIDE.md](USER_GUIDE.md)；需要向用户提供操作说明时可引用。
