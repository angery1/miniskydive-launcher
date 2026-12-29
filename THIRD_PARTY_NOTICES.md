# 第三方项目与许可 · Third-party notices

MiniSkydive Launcher 是独立维护的 Windows 前端和 MCP 适配器。原创部分采用 [MIT](LICENSE)。以下项目、商标和可选模型分别归其权利人所有。本项目与上游团队、OpenAI、DeepSeek 和 Google 均无官方关联。

This independently maintained Windows frontend and MCP adapter uses the [MIT License](LICENSE) for its original contributions. Third-party code, assets, products and models retain their own terms. This project has no official affiliation with the upstream maintainers, OpenAI, DeepSeek or Google.

## 随仓库或发行包提供 · Redistributed files

| 项目 / Project | 来源与用途 / Source and use | 许可 / Terms |
|---|---|---|
| [MiG-NJU/MiniSkydive](https://github.com/MiG-NJU/MiniSkydive/tree/f64c0325d63e551028caa061f39ce9ee43fbe7ef) | 固定提交 `f64c0325d63e551028caa061f39ce9ee43fbe7ef`。桌面代理、Windows 悬浮窗、应用图标。The Windows ZIP contains selected unmodified Python source files, icon and license under `app/`. The Git checkout fetches those files at setup. [File manifest](upstream.lock.json) | [Apache-2.0](licenses/MiniSkydive-Apache-2.0.txt) |
| [MiniSkydive logo](https://github.com/MiG-NJU/MiniSkydive/blob/f64c0325d63e551028caa061f39ce9ee43fbe7ef/assets/logo.png) | `assets/logo.png` 来自上述提交。The native executable wraps the original PNG in a Windows icon container. It is visible in launcher screenshots. | [Upstream license](licenses/MiniSkydive-Apache-2.0.txt) |
| [DaveGamble/cJSON](https://github.com/DaveGamble/cJSON/tree/v1.7.19) | `vendor/cJSON.c` and `vendor/cJSON.h`, v1.7.19, compiled into `MiniBridge.exe` for JSON-RPC and `MiniSkydive.exe` for update metadata. Copyright (c) 2009-2017 Dave Gamble and cJSON contributors. | [MIT](vendor/LICENSE) |

本项目在外层增加 Win32 启动器、账号级密钥存储、客户端注册、按需进程管理、模型路由和限定窗口验证。未修改随包提供的上游源文件。请同时保留以上第三方声明和许可。

The project adds native controls, per-account key storage, client setup, worker lifecycle management, provider routing and a bounded verification window. The upstream runtime files in the distribution are unchanged. Keep the notices and licenses with copies.

## 独立安装的依赖 · Separately installed dependencies

安装脚本将依赖装入本地虚拟环境。仓库和发行包均不附带这些项目的 wheel、虚拟环境或模型权重。Each package retains its own license. See [requirements.txt](requirements.txt) and [setup_launcher.py](setup_launcher.py) for version constraints.

| 功能 / Use | 项目 / Projects |
|---|---|
| 网络与服务 / HTTP and local service | [HTTPX](https://github.com/encode/httpx), [Starlette](https://github.com/encode/starlette), [Uvicorn](https://github.com/Kludex/uvicorn), [websockets](https://github.com/python-websockets/websockets), [python-multipart](https://github.com/Kludex/python-multipart) |
| 数据与图片 / Data and imaging | [NumPy](https://github.com/numpy/numpy), [Pydantic](https://github.com/pydantic/pydantic), [Pillow](https://github.com/python-pillow/Pillow), [MSS](https://github.com/BoboTiG/python-mss) |
| 本地语音 / Audio and inference | [python-sounddevice](https://github.com/spatialaudio/python-sounddevice), [ONNX Runtime](https://github.com/microsoft/onnxruntime), [sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx), [Silero VAD](https://github.com/snakers4/silero-vad) |
| 可选语音权重 / Optional model | [SenseVoice](https://github.com/QwenAudio/SenseVoice), [sherpa-onnx INT8 conversion](https://huggingface.co/csukuangfj/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17), [model terms](https://github.com/QwenAudio/SenseVoice/blob/main/MODEL_LICENSE.md). 请在下载前阅读模型条款。Review the separate model terms before download. |
| 工具链 / Toolchain | [Python](https://www.python.org/), [MinGW-w64](https://www.mingw-w64.org/), [GCC and its runtime exception](https://www.gnu.org/licenses/gcc-exception-3.1.html), [Microsoft Windows APIs](https://learn.microsoft.com/en-us/windows/win32/) |

## 外部产品和协议 · External products and protocols

[Model Context Protocol](https://modelcontextprotocol.io/), [Codex](https://developers.openai.com/codex/mcp/), [Antigravity Desktop and CLI](https://antigravity.google/docs/mcp/), [DeepSeek API](https://api-docs.deepseek.com/) and [OpenAI API](https://developers.openai.com/api/) are referenced for interoperability. 客户端、服务账号和 API 额度需自行准备。The release includes no client software, accounts, API credits or credentials.
