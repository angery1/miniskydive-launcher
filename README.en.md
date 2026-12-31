<p align="center"><img src="docs/images/cover.svg" alt="MiniSkydive Launcher · Windows x64" width="100%"></p>

# MiniSkydive Launcher

[中文](README.md)　·　**English**　·　[Download for Windows x64](https://github.com/angery1/miniskydive-launcher/releases/latest)　·　[Visual guide](docs/guide.md)　·　[Credits](THIRD_PARTY_NOTICES.md)

Pick **DeepSeek or OpenAI GPT** for screen-based desktop actions. Send tasks from **Codex, Antigravity Desktop, the Antigravity CLI (`agy`)** or the **standalone floating bar**. The native launcher exits once it opens the target.

The launcher UI is in Simplified Chinese. This guide maps the controls to English.

<p align="center"><img src="docs/images/launcher.png" alt="First run with DeepSeek and Codex selected, before adding a key" width="570"></p>

## Pick a model in v1.2.0

Open **API 设置** or switch providers to fetch models with the saved official key. Expand the model field and search or click a row. **保存并返回** saves your choice. Browsing the list leaves the current model unchanged.

<p align="center"><img src="docs/images/api-models.png" alt="Search models and switch between candidates and the full catalog" width="570"></p>

This screenshot uses sample data. Your account determines the names and count. **Upgrading from v1.1?** Open **更新中心 → 检查更新 → 安装新版** (Update Center → Check → Install).

## Update Center

**Upgrading from v1.0.0?** Extract the [Windows release ZIP](https://github.com/angery1/miniskydive-launcher/releases/latest) to a separate folder. Run the new `Upgrade.cmd` and select your existing installation. It backs up the program files it changes and keeps your keys, profiles and MCP paths. For a fresh install, use the quick start below.

Open **更新中心** to install stable releases, try an upstream MiniSkydive commit, run the official CLI updater, open the desktop clients’ update pages or roll back the last application update. The optional daily check runs on first launch. Installation requires confirmation. No resident update service is installed.

<p align="center"><img src="docs/images/updates.png" alt="Versions, official client controls, release channels and rollback" width="570"></p>

[Upgrade, rollback and recovery guide](docs/updates.md#english)

## Quick start

1. Use 64-bit Windows and [Python for Windows](https://www.python.org/downloads/windows/) 3.11 or newer with Tcl/Tk. Python 3.12 x64 is recommended. Install your preferred client separately. The floating bar works on its own.
2. Download the `windows-x64.zip` asset from [Releases](https://github.com/angery1/miniskydive-launcher/releases/latest), extract it to a writable folder you plan to keep and run `Install.cmd`. Setup downloads Python packages. Enter `1` for all clients, `2` for Codex, `3` for both Antigravity clients, or `0` for the floating bar alone.
3. Open **API 设置** (API settings), choose a provider, enter your key and click **刷新** (Refresh). Pick a model and click **保存并返回** (Save and return). Select a control mode and click the blue **打开** (Open) button. Start a new conversation after registering MCP for the first time.

For everyday use, open `MiniSkydive.exe`. When a client is already running, choose a model and click **仅应用选择** (Apply only). This sets the shared default for subsequent MCP calls that omit `provider`. The model in Codex or Gemini itself stays unchanged.

> [!IMPORTANT]
> Real tasks can operate the mouse and keyboard and send screenshots and instructions to the selected API. Usage charges may apply. Hide confidential information before running a task. Press **Esc** to request a stop. For simulations, cross-check results against data, scripts or logs.

For voice input, quit the bar, review the [model terms](THIRD_PARTY_NOTICES.md) and run `InstallVoice.cmd` to download and verify SenseVoice. Text input and MCP work without the voice model.

## Verify the connection

Ask your client to perform a local status check.

> Call only the miniskydive computer_delegate tool with {}. Report the default provider, model and key status.

Look for `status=ready` and `key_saved=true` for your provider. This checks local availability without capturing the screen or calling a downstream model. Account credit and model access are checked only when you make a real request.

For a small paid test, let the model click once inside a disposable verification window.

> Call miniskydive computer_delegate with {"test_window":true}. Omit provider and report verified_click.

| Test window | Confirmed click |
|---|---|
| ![One blue VERIFY button](docs/images/verify.png) | ![A successful click](docs/images/success.png) |

Try either example with its test window already open.

- **Office** — Use MiniSkydive to type “Connection verified” in the blank Notepad window. Leave it open and unsaved.
- **Simulation** — Use MiniSkydive to read the visible parameter names, values and units in the current dialog. Do not edit or start the solver.

## API settings

<p align="center"><img src="docs/images/api-settings.png" alt="Blank settings panel for the model, base URL and API key" width="570"></p>

| Service | Editable preset | Base URL |
|---|---|---|
| DeepSeek | `deepseek-flash` | `https://api.deepseek.com` |
| OpenAI GPT | `gpt-6.1-terra` | `https://api.openai.com/v1` |

### Reading the list

- The [DeepSeek catalog](https://api-docs.deepseek.com/api/list-models/) reports supported modalities. Models explicitly lacking image input or text output and retired models are labelled and unavailable for desktop work.
- The [OpenAI list](https://developers.openai.com/api/reference/resources/models/methods/list) shows models visible to your key. Without capability metadata, **候选** (Candidate) is a name-based suggestion. Check image input and Chat Completions support before use. **全部模型** shows all entries. Search by substring, navigate with the arrow keys, press Enter to select or Esc to collapse.
- A new key is used to query the catalog only when you click Refresh or expand the picker. Queries go directly to the selected official provider with redirects disabled. They send no screenshots or chat content. The catalog stays in memory while editing. A network or permission error keeps your current choice.
- Custom HTTPS destinations use a separate credential and manual model ID. The picker never queries a custom endpoint. Omit the `/chat/completions` suffix. Use **恢复官方配置** to restore the original URL and model.

<p align="center"><img src="docs/images/deepseek-models.png" alt="Sample DeepSeek list showing image input support" width="520"></p>

Credentials are encrypted locally with [Windows DPAPI](https://learn.microsoft.com/en-us/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata) under your current account. Keep the installation directory private. Share a fresh repository checkout when you need to share source.

## What stays running

![MCP clients connect through the bridge. The floating bar uses the runtime directly. Each task uses one provider.](docs/images/routing.svg)

- The launcher exits on launch or Apply. It has no system tray agent or startup entry.
- A client holds a small `MiniBridge.exe` process for the lifetime of its MCP connection. Handshake and discovery run natively. A Python worker starts on each tool call and exits after the response. Disconnecting the client releases the bridge.
- The floating bar has its own runtime. **已暂停** means voice input is paused. Text still works. To return to MCP, click the list icon next to the gear, then **退出程序** (Quit).
- One task controls the desktop at a time. If you see `desktop_busy`, finish the current task or quit the floating bar.

[Four modes and troubleshooting](docs/guide.md) · [Build, test and uninstall](docs/build.md)

## Credits and license

This is an independent Windows frontend and MCP integration. The engine, companion and icon come from [MiG-NJU/MiniSkydive](https://github.com/MiG-NJU/MiniSkydive/tree/f64c0325d63e551028caa061f39ce9ee43fbe7ef). The bridge uses [cJSON](https://github.com/DaveGamble/cJSON/tree/v1.7.19).

Original launcher contributions are [MIT licensed](LICENSE). Third-party software, the upstream icon and optional models retain their own terms. See [Third-party notices](THIRD_PARTY_NOTICES.md).
