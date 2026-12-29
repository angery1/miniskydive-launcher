# 四种入口 · Four ways to start

[中文首页](../README.md) · [English](../README.en.md) · [Build & uninstall](build.md)

## Codex

使用 Codex 桌面应用时，先选服务，再点「打开 Codex」。如果客户端已经在运行，点「仅应用选择」即可。新开对话，告诉 Codex **用 MiniSkydive** 执行一项具体操作。

Select a provider, then **打开 Codex** (Open Codex). If already open, click **仅应用选择** (Apply only). The launcher targets the Windows desktop package. Ask for **MiniSkydive** explicitly in a new conversation.

<p align="center"><img src="images/launcher.png" alt="Codex with DeepSeek selected" width="520"></p>

## Antigravity Desktop

选择「Antigravity」打开桌面应用。进入 **Customizations → Installed → MCP Servers**，展开 `miniskydive`，应能看到 `computer_delegate`。旧版 IDE 是另一款客户端。

Select **Antigravity** for the desktop application. Check **Customizations → Installed → MCP Servers → miniskydive** for the `computer_delegate` tool. This entry targets the Antigravity desktop app. The legacy IDE has a different installation path.

<p align="center"><img src="images/antigravity.png" alt="Antigravity with GPT selected" width="520"></p>

## Anti CLI · agy

选择「Anti CLI」，在终端中输入 `/mcp` 查看服务。进入默认工作目录 `workspace` 后，可以用自然语言描述要执行的任务。

**Anti CLI** opens `agy` in the launcher's `workspace` directory. Enter `/mcp` to check tool availability before sending a request.

<p align="center"><img src="images/cli.png" alt="Antigravity CLI with DeepSeek selected" width="520"></p>

## 独立悬浮窗 · Floating bar

选择「独立悬浮窗」。悬浮条位于屏幕底部，默认暂停语音。可直接打字并按 Enter 发送。运行任务时按 Esc 请求停止。点齿轮左边的列表按钮，选择「退出程序」，即可释放桌面控制权。

Select **独立悬浮窗**. Type into the bar at the bottom of the screen and press Enter. The mic starts paused. Press Esc to request a stop. Use the list icon immediately left of the gear and choose **退出程序** (Quit) to release desktop control.

<p align="center"><img src="images/floating-mode.png" alt="Standalone floating mode selected" width="520"></p>

## 快速排查 · Troubleshooting

| 现象 / Symptom | 处理 / Check |
|---|---|
| `desktop_busy` | 退出悬浮窗或等待任务结束。Quit the bar or wait for the active task. |
| `missing_key` | 在「API 设置」里填写所选服务的密钥。Enter a key in API settings for the chosen service. |
| `model_not_found` | 核对账号可用的图像模型。Select a vision model enabled for your account. |
| 工具未显示 / Tool missing | 完整退出并重开客户端，检查 MCP 配置路径。Restart the client after registration and verify its config file. |
| 客户端路径不一致 / Client not found | 单独打开客户端并点「仅应用选择」。Launch the client yourself, then use Apply only. See [client paths](../native/clients.hpp). |
| 改了模型仍在用旧配置 / Wrong provider | 检查命令有无显式指定 `provider`，并等待旧任务结束。An explicit provider overrides the shared default. The next call reads new settings. |

状态查询可直接从安装目录执行。The following local check does not capture the desktop.

```powershell
.\app\.venv\Scripts\python.exe -I -B .\bin\check.py health
```
