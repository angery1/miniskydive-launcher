# 更新中心 · Update Center

[中文首页](../README.md)　·　[English](../README.en.md)　·　[Windows x64](https://github.com/angery1/miniskydive-launcher/releases/latest)

## 从旧版升级

**v1.0.0 用户需要手动升级一次。** 先结束桌面任务并退出悬浮窗、启动器。把新发行包解压到一个临时目录，运行其中的 `Upgrade.cmd`。输入原来放置 `MiniSkydive.exe` 的目录，确认后输入 `y`。看到成功提示后，从**原目录**打开启动器。原有快捷方式和 MCP 路径继续有效。

如果你正在全新安装，请直接解压到固定目录，运行 `Install.cmd`。已在用 v1.1 或更高版本时，点击右上角「更新中心」即可。也可以用 `MiniSkydive.exe --updates` 直接进入。

<p align="center"><img src="images/updates.png" width="570" alt="启动器内的五个组件、检查频率、稳定通道和回退按钮"></p>

## 哪些内容会变化

| 组件 | 如何更新 | 如何撤回 |
|---|---|---|
| 启动器、MCP 桥接与适配代码 | 从本项目的最新正式 Release 检查版本，点击「安装新版」并确认 | 「回退版本」 |
| MiniSkydive 核心 | 稳定模式随发行包更新。尝鲜模式可单独确认安装上游 main 的指定提交 | 切回稳定模式并点「恢复稳定版」，或回退最近一次更新 |
| Anti CLI | 「官方更新」调用本机的 `agy update` | 由 Google 管理 |
| Antigravity 桌面版 | 查看已安装和已下载版本，打开客户端完成更新 | 由 Google 管理 |
| Codex | 打开 Microsoft Store 的应用页面 | 由商店或管理员管理 |

「更新全部」会列出本次操作，再请求确认。它涵盖有新版时的启动器及其稳定核心，以及已安装的 CLI。**尝鲜核心需要单独确认**。桌面客户端由各自的官方入口管理。CLI 更新结果与启动器的回退相互独立。已经连接的 MCP 客户端可能继续使用旧桥接进程，下次重连即可使用新版本。

默认每天首次打开时匿名查询一次 GitHub。关掉「每天首次打开时检查」即可只在点击时联网。没有开机任务、定时任务或常驻更新服务。检查工作放在 Windows 作业对象中，关闭窗口会结束未完成的检查。进入实际写入阶段后，关闭请求会等到程序完成验证或还原，以免留下半套文件。

### 安全与恢复

- 检查只访问本项目的正式发行信息和上游提交号。更新工具无需 API 密钥，无需 GitHub 登录。它不会把配置、聊天或截图附带到请求中。
- 稳定版核对 GitHub 下载地址、文件大小、资产摘要、`SHA256SUMS.txt`、程序清单以及上游文件摘要。发行文件未使用 Authenticode 签名。使用前请核对仓库所有者及来源。
- 尝鲜版会执行上游代码，可能不兼容，运行时具有当前用户权限。请先[审阅上游提交](https://github.com/MiG-NJU/MiniSkydive/commits/main/)。检查后若上游再次变动，需重新确认。已开启尝鲜模式也不会后台安装。
- 更新只改动程序文件和独立的 `core/`。原始 `app/`、Python 虚拟环境、`private/`、`config/`、模型、工作区和客户端注册项保留。不会自动执行 pip 升级。新版本所需依赖不兼容时，启动器会在导入或握手检查失败后还原文件。
- 每次更新前备份本次要替换的文件，只保留上一份可回退的版本。写入后验证文件、核心导入和 MCP 工具列表。此检查不调用模型，也不验证模型账号额度。失败时尝试自动还原。若断电或系统中断，重新打开后点「中断恢复」。无法打开程序时，从新解压的发行包运行 `Restore.cmd` 并选择原目录。
- 版本检查失败时可离线启动。请检查网络或 GitHub 请求频率限制后再点「检查更新」。如需反馈问题，请只描述版本、错误提示和重现步骤，勿上传安装目录、备份或配置。

---

## English

**One-time upgrade from v1.0.0** — Finish any desktop task and quit the launcher and floating bar. Extract the new release ZIP into a separate temporary folder. Run its `Upgrade.cmd`, enter the existing installation folder containing `MiniSkydive.exe`, then confirm with `y`. Reopen the launcher in the **original folder**. Your shortcuts and MCP registrations keep the same paths.

New installations use `Install.cmd`. From v1.1 onward, open **更新中心** (Update Center) in the top right or run `MiniSkydive.exe --updates`.

| Control | Behavior |
|---|---|
| 检查更新 · Check | Request public GitHub release metadata and the upstream commit ID. No provider credentials are required. |
| 安装新版 · Install | Download the stable launcher, bridge, adapters and tested MiniSkydive runtime. |
| 稳定模式 / 尝鲜模式 · Stable / Preview | Stable follows launcher releases. Preview offers the current upstream commit for a separate, explicit confirmation. Switch back and select 恢复稳定版 to restore the pinned core. |
| 更新全部 · Update all | Confirm the available stable bundle and the installed Google CLI. Preview is always a separate action. |
| 官方更新 · CLI | Run the detected [official CLI update command](https://antigravity.google/docs/cli/reference/). The launcher checks common locations including both the current and legacy Windows installations. |
| 打开应用 / 去安装 · Antigravity | Open [Antigravity Desktop](https://antigravity.google/releases/) to complete its own update. |
| 打开商店 · Codex | Open the Store listing for the installed Windows package. [Store update settings](https://support.microsoft.com/en-us/accounts-billing/get-updates-for-apps-and-games-in-microsoft-store). |
| 回退版本 · Roll back | Restore the previous set of changed application files. Client updates remain under their own installers. |

The daily check is enabled by default. Toggle **每天首次打开时检查** to disable it. Checks do not install anything. There is no updater service, scheduled task or tray application. Closing the launcher cancels a check and its child processes. During a confirmed file commit the launcher finishes validation or recovery before closing.

The stable installer checks the GitHub release asset digest, published SHA-256 file, program manifest and pinned runtime hashes before writing. The builds are unsigned. Review the project source and publisher. Preview executes [upstream code](https://github.com/MiG-NJU/MiniSkydive/commits/main/) with your desktop permissions. It may be incompatible. If the upstream commit changes after the check, check again before confirming.

Updates use an isolated `core/` overlay. They leave the original `app/`, Python environment, local keys, API profiles, models, workspaces and client registrations intact. Existing MCP connections may keep the old bridge until they reconnect. Updates do not upgrade Python packages. Import and MCP handshake checks do not submit desktop tasks or validate account balances.

The updater retains one previous file set under `backups/updates/`. A failed validation triggers automatic restoration. After interruption, select **中断恢复** or run `Restore.cmd` from a fresh release ZIP and choose the existing folder. A failed network check does not prevent offline startup. Never upload the installation folder, credentials, client configs or backups.
