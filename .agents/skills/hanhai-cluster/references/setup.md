# 连接配置与排障

## 本地环境与配置

手动登录和 Codex 应使用同一 WSL 发行版 `Ubuntu`、用户 `YOUR_WSL_USER`、SSH 配置及 `ControlPath`。在本地检查：

```bash
whoami
ssh -V
ssh -G hanhai
```

若用户从 PowerShell 打开该环境：

```powershell
wsl.exe -d Ubuntu -u YOUR_WSL_USER
```

随后在 WSL 中登录；Windows 自带 `ssh.exe` 不使用 WSL 的 Unix socket。

当前 SSH 别名已配置。仅在用户请求配置或修复且确有需要时修改本地文件，先检查现有内容，保留其他主机块，不重复添加 `Host hanhai`。

```bash
mkdir -p ~/.ssh
chmod 700 ~/.ssh
touch ~/.ssh/config
chmod 600 ~/.ssh/config
```

将 `YOUR_HPC_LOGIN_HOST` 和 `YOUR_HPC_USER` 替换为集群分配的地址和账号，再写入本地 `~/.ssh/config`：

```sshconfig
Host hanhai
    HostName YOUR_HPC_LOGIN_HOST
    User YOUR_HPC_USER
    ServerAliveInterval 60
    ServerAliveCountMax 3
    ControlMaster auto
    ControlPath ~/.ssh/cm-%C
    ControlPersist 8h
```

## 认证与验证

首次认证或连接失效时，用户在本地终端运行：

```bash
ssh hanhai
```

首次连接先核对服务器主机指纹，再按提示输入密码和 Edge 认证扩展中的验证码。自动化检查使用 `BatchMode=yes`，手动认证不使用该选项。

登录后在另一个本地终端检查：

```bash
ssh -O check hanhai
ssh -o BatchMode=yes -o ConnectTimeout=10 hanhai 'hostname; id -un; pwd'
```

正常情况下，第一个命令显示 `Master running (pid=...)`，第二个无需重新认证即可执行。示例中的账户占位符是 `YOUR_HPC_USER`，主目录是 `/home/caiyouchenggroup/YOUR_HPC_USER`。

## 复用与 tmux

`ControlMaster auto` 让后续 SSH 进程通过本地 Unix socket，在同一条已认证的网络连接上创建独立通道。它们不会向用户的交互终端输入命令。SCP/SFTP 可通过同一配置复用连接。

`ControlPersist 8h` 是后台主连接没有客户端连接时的空闲保留时间，不是首次登录后的固定有效期。网络、WSL 或服务器重启都可能使连接提前失效。

需要保留交互式 shell 时，在 **远程终端**执行：

```bash
tmux new -As main
```

`Ctrl-b` 后按 `d` 分离。重新登录后用同一命令尝试恢复会话。tmux 的存续与本地 SSH 连接的存续独立。

## 按报错处理

| 现象 | 判断与处理 |
| --- | --- |
| 控制 socket 不存在 | 检查本地发行版、用户和 `ssh -G hanhai`。环境正确时让用户重新认证。 |
| socket 存在，远程命令失败 | 查看实际报错，可能是已失效的网络连接；不能仅凭 socket 判定健康。 |
| `Host key verification failed` | 尚未进入账户认证。让用户交互式登录并核对指纹；密钥变化先确认原因，不自动删除记录或禁用检查。 |
| `Permission denied` | 检查有效用户名；用户按手动登录提示确认密码和验证码。 |
| 超时或拒绝连接 | 检查本地网络及目标地址端口，重做 OTP 不会修复网络错误。 |
| `Host: command not found` | 配置被当作 shell 命令执行；应编辑 `~/.ssh/config`。 |
| 远程路径展开到本地目录 | 使用确认过的绝对远程路径，检查两层 shell 的引号。 |

不要为修复 SSH 而在集群部署 Codex、VPN 或它们的代理。

## 主动结束连接

仅在用户要求时在本地执行：

```bash
ssh -O exit hanhai
```

这会关闭主连接及其承载的活动通道，下一次通常需重新认证；它不等同于取消已经提交的 Slurm 作业。
