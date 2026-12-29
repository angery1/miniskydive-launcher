<p align="center"><img src="docs/images/cover.svg" alt="MiniSkydive Launcher · Windows x64" width="100%"></p>

# MiniSkydive Launcher

**中文**　·　[English](README.en.md)　·　[下载 Windows x64](https://github.com/angery1/miniskydive-launcher/releases/latest)　·　[图解指南](docs/guide.md)　·　[第三方项目](THIRD_PARTY_NOTICES.md)

一个轻量的 Windows 启动器。打开后，选 **DeepSeek 或 GPT** 负责看屏幕和操作鼠标，再选 **Codex、Antigravity 桌面版、Anti CLI 或独立悬浮窗** 来下达任务。程序打开目标后自动退出。

A native Windows launcher for [MiniSkydive](https://github.com/MiG-NJU/MiniSkydive). Choose DeepSeek or OpenAI GPT, then use Codex, Antigravity Desktop, the `agy` CLI or the standalone floating bar.

<p align="center"><img src="docs/images/launcher.png" alt="首次启动界面，选择 DeepSeek 和 Codex，尚未配置密钥" width="570"></p>

## v1.1.0 更新中心

**从 v1.0.0 升级**　把 [Windows 发行包](https://github.com/angery1/miniskydive-launcher/releases/latest) 解压到新目录，运行新包里的 `Upgrade.cmd`，选择旧版所在目录。程序会备份即将替换的文件，保留原来的 API 配置和密钥。首次安装请看下方「三步开始」。

打开右上角「更新中心」，可以检查正式版、切换 MiniSkydive 稳定或尝鲜通道、更新 agy、打开两个桌面客户端的官方更新入口，也可以回退上一次程序更新。每天首次打开时只检查版本，安装需要确认。没有常驻更新服务。

<p align="center"><img src="docs/images/updates.png" alt="更新中心显示组件版本、更新入口、通道和回退选项" width="570"></p>

[升级、回退和中断恢复指南](docs/updates.md) · [English update guide](docs/updates.md#english)

## 三步开始

1. 准备 Windows x64 和 [Python](https://www.python.org/downloads/windows/) 3.11 以上版本，推荐 64 位 Python 3.12，保留安装器中的 Tcl/Tk 组件。只需提前安装你要用的客户端，独立悬浮窗可以单独使用。
2. 在 [Releases](https://github.com/angery1/miniskydive-launcher/releases/latest) 下载带 `windows-x64.zip` 的发行包，完整解压到可写的固定目录。双击 `Install.cmd`。首次安装需要联网下载 Python 依赖。选择 `1` 注册全部客户端，`2` 只注册 Codex，`3` 注册 Antigravity 桌面版和 CLI，`0` 仅安装悬浮窗。
3. 点右上角「API 设置」，选服务，填写自己的密钥，点击「保存并返回」。选择一个操控入口并点右下角蓝色按钮。首次注册 MCP 后，建议在客户端新开会话。

**日常只需打开 `MiniSkydive.exe`。** 如果客户端已经在运行，改选模型后点击「仅应用选择」。三个 MCP 入口共用此选项，下一次省略 `provider` 的任务就会生效。上层 Codex 或 Gemini 的模型不会因此改变。

> [!IMPORTANT]
> 实际任务会将屏幕截图和指令发送到所选 API，并可能产生费用。先收起密码、个人信息和不宜外发的工程内容。模型能操作真实鼠标和键盘。运行时按 **Esc** 请求停止。仿真结果请通过原始数据、脚本或日志复核。

如果要用语音，关闭悬浮窗，阅读[模型条款](THIRD_PARTY_NOTICES.md)后运行 `InstallVoice.cmd` 下载并校验可选的 SenseVoice 模型。打字和 MCP 无需这一步。

## 怎样判断接通了

在 Codex、Antigravity 或 `agy` 里发一条只查状态的指令。

> 请只调用 miniskydive 的 computer_delegate，参数为 {}。告诉我默认服务、模型名称和密钥是否就绪。

应看到 `status=ready`，所选服务的 `key_saved=true` 表示本机可以读取密钥。状态查询不截屏、不调用下游模型，也不验证余额或模型权限。

如果想验证实际操作，可在客户端发送以下指令。它会弹出一次性窗口，允许在测试按钮内点击一次，并产生少量 API 用量。验证通过时返回 `verified_click=true`。

> 只调用 miniskydive 的 computer_delegate，参数为 {"test_window":true}。不要指定 provider，完成后报告 verified_click。

| 操作前 | 验证通过 |
|---|---|
| ![蓝色 VERIFY 测试按钮](docs/images/verify.png) | ![临时窗口已确认一次点击](docs/images/success.png) |

下面两条指令可用来试办公和仿真界面。请先打开对应的测试文件或窗口。

- **办公**　用 MiniSkydive，在当前空白记事本输入“联调成功”，不要保存、不要关闭。
- **仿真**　用 MiniSkydive，只读取当前参数对话框内可见的字段、数值和单位。不要修改参数，也不要启动仿真。

## 接口和密钥

<p align="center"><img src="docs/images/api-settings.png" alt="空白 API 设置页，可以更换模型、基础地址和密钥" width="570"></p>

| 服务 | 随附的模型预设 | 基础地址 |
|---|---|---|
| DeepSeek | `deepseek-flash` | `https://api.deepseek.com` |
| OpenAI GPT | `gpt-6.1-terra` | `https://api.openai.com/v1` |

预设可以修改。实际模型可用性取决于账号与服务商，选择支持图片输入和 Chat Completions 的模型。地址末尾无需填写 `/chat/completions`。使用自定义 HTTPS 地址时，需要单独的密钥并确认接收截图的目标。

密钥由 [Windows DPAPI](https://learn.microsoft.com/en-us/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata) 按当前登录用户加密。不要提交或分享安装目录。需要分享代码时，请从本仓库重新下载源码。

## 运行方式

![三个客户端经过 MCP 连接，悬浮窗直接进入运行时。每次任务选择一家 API。](docs/images/routing.svg)

- 点击「打开」后，启动器退出。没有托盘程序，也不注册开机自启。
- 客户端连接期间保留轻量的 `MiniBridge.exe`。握手和列举工具无需启动 Python。调用工具时按需启动 Python，任务结束后回收。客户端断开时桥接进程退出。
- 独立悬浮窗使用单独的运行时。看到「已暂停」仍能打字。要切回 MCP，点齿轮左侧的列表图标，再点「退出程序」。
- 同一桌面一次只执行一项任务。出现 `desktop_busy` 时先确认上一个任务是否已结束。

[查看四种入口和故障排查](docs/guide.md) · [从源码构建、测试和卸载](docs/build.md)

## 项目与许可

本仓库是独立的 Windows 启动器和 MCP 适配项目。桌面执行引擎、悬浮窗和图标来自 [MiG-NJU/MiniSkydive](https://github.com/MiG-NJU/MiniSkydive/tree/f64c0325d63e551028caa061f39ce9ee43fbe7ef)，MCP 桥接使用 [cJSON](https://github.com/DaveGamble/cJSON/tree/v1.7.19)。感谢上游维护者。

原创部分采用 [MIT](LICENSE)。上游代码、图标、第三方库及可选模型沿用各自条款，详见[第三方项目与许可](THIRD_PARTY_NOTICES.md)。
