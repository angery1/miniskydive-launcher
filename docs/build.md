# 安装、构建和卸载 · Install, build and uninstall

[中文首页](../README.md) · [English](../README.en.md) · [Credits](../THIRD_PARTY_NOTICES.md)

## 发行包 · Release ZIP

从 [Releases](https://github.com/angery1/miniskydive-launcher/releases/latest) 下载 Windows x64 ZIP 和 `SHA256SUMS.txt`。在 PowerShell 中运行以下命令，核对其中的 SHA-256 值。安装包未进行 Authenticode 签名。

Download the Windows x64 ZIP and `SHA256SUMS.txt`. Compare the hash before extracting. The executables are unsigned.

```powershell
Get-FileHash .\MiniSkydive-Launcher-v1.2.0-windows-x64.zip -Algorithm SHA256
```

在可写目录完整解压并运行 `Install.cmd`。发行包已有两个原生程序和清单中的上游文件。首次运行需要联网安装 Python 依赖。安装程序将 Python 环境放在 `app/.venv`，保留已有 `config/profiles.toml`，不要求输入密钥。

Extract into a writable directory and run `Install.cmd`. The ZIP includes both native programs and a checked subset of the upstream runtime. Python dependencies are installed into `app/.venv`. Setup preserves an existing local profile and never asks for credentials.

已经安装的用户请看[更新与恢复](updates.md)。For an existing installation, see [Update Center](updates.md#english).

## 从源码开始 · Source checkout

准备 64 位 Windows、Python 3.11 以上版本（含 Tkinter），以及 PATH 可用的 64 位 MinGW-w64 `gcc`、`g++`、`windres`。源码安装会从 GitHub 下载固定版本的上游压缩包，核对 [SHA-256 文件清单](../upstream.lock.json) 后只提取运行所需的文件。

Use 64-bit Windows, Python 3.11+ with Tkinter and MinGW-w64 x64. Place `gcc`, `g++` and `windres` on PATH. Setup builds the binaries if missing and downloads a pinned archive from GitHub. Only manifest-listed files with matching SHA-256 digests are extracted.

```powershell
git clone https://github.com/angery1/miniskydive-launcher.git
Set-Location miniskydive-launcher
py -3 -I -B setup_launcher.py --interactive
.\MiniSkydive.exe
```

- `py -3 -I -B build.py` 仅编译，产物位于 `build/`。Build only. Copy `MiniSkydive.exe` to the root and `MiniBridge.exe` to `bin/` to replace an existing build after closing all clients.
- `py -3 -I -B setup_launcher.py` 仅初始化悬浮窗依赖。Without `--clients` or `--interactive` the installer leaves existing MCP clients untouched.
- `py -3 -I -B setup_launcher.py --clients codex antigravity` 注册三个客户端。Use either client name alone for selective registration. Antigravity Desktop and CLI share the Google entry.
- `--source-zip PATH` 指向已下载的上游 ZIP。Use a local copy of the pinned GitHub archive.
- `--voice` 下载并校验可选 SenseVoice 权重。You can run `InstallVoice.cmd` after initial setup. Review the [model terms](../THIRD_PARTY_NOTICES.md) first. The default launcher leaves voice weights unloaded until needed.

## 核验 · Tests

```powershell
py -3 -B -m unittest discover -s tests -v
.\app\.venv\Scripts\python.exe -I -B .\bin\check.py health
```

测试使用临时目录或本机状态查询。安装前会跳过 MCP 传输检查。Tests use synthetic configuration or the local status tool. The transport check skips before setup. Neither command sends an API request.

## 维护者发布步骤 · Building a release

将 `version.txt` 更新为新的三段式版本号，按需审核并更新上游文件清单和许可证。提交源码后，在干净的 Git 工作区准备与清单一致的 `app/`，运行下方命令。打包器只读取清单内的 Git 文件、两个编译程序和逐个校验的上游文件。请在新目录完成升级、回退测试和密钥扫描，再将 `dist/` 内的 ZIP 与 `SHA256SUMS.txt` 一起上传到对应的 GitHub 正式 Release，标签格式为 `vX.Y.Z`。

Change `version.txt`, review any changed upstream files and licenses, and commit the source. In a clean Git checkout with the pinned runtime in `app/`, run the commands below. The packer reads only allowlisted Git files, the two executables and verified upstream files. Test upgrade and rollback in a disposable folder and scan the extracted archive for secrets. Publish the Windows ZIP and `SHA256SUMS.txt` together in a stable GitHub release tagged `vX.Y.Z`. The updater reads the latest stable release, so a change pushed only to main will not trigger installation.

```powershell
py -3 -I -B build.py
py -3 -B -m unittest discover -s tests -v
py -3 -I -B tools\package_release.py
```

## MCP 配置和卸载 · Registration and uninstall

| 客户端 / Client | 用户级配置 / User configuration |
|---|---|
| Codex | `%USERPROFILE%\.codex\config.toml` → `[mcp_servers.miniskydive]` |
| Antigravity Desktop + CLI | `%USERPROFILE%\.gemini\config\mcp_config.json` → `mcpServers.miniskydive` |

注册时会为非空的原有配置创建当前用户加密备份，保存在安装目录的 `backups`。如存在同名但路径不同的条目，安装程序会停止并保留该条目。安装后移动目录会导致绝对路径失效。

Setup encrypts backups of nonempty client configs under `backups` before writing. Conflicting entries stop registration. Client configs use absolute paths, so register again after moving an installation.

卸载前先退出悬浮窗和客户端。从上表的配置中仅移除 `miniskydive` 条目，保留其他服务器。确认不再需要本地密钥、配置和备份后，再移除安装目录。

Quit the floating companion and clients. Remove just the entries named `miniskydive` in the files above. Keep unrelated servers intact. Remove the installation directory only when its encrypted keys, settings and backups are no longer needed.
