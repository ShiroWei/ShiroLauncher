<div align="center">

<img src="docs/icon.png" alt="ShiroLauncher" width="128">

# ShiroLauncher

**一款轻量、快速、可扩展的原生 Windows 启动器**

**Lightweight · Responsive · Extensible · Native-first**

![Platform](https://img.shields.io/badge/Platform-Windows%20x64-blue)
![Language](https://img.shields.io/badge/Language-C%2B%2B20-blue)
![UI](https://img.shields.io/badge/UI-Win32%20%2B%20WebView2-purple)
![License](https://img.shields.io/badge/License-MIT-green)

**快速唤出 · 即时搜索 · 插件扩展 · 轻量运行**

*Fast Access · Instant Search · Plugin Extensibility · Low Resource Usage*

</div>

---

## ✨ 核心功能 | Features

- **应用搜索 | Application Search** — 快速搜索并启动本地应用，支持中文拼音及首字母匹配。
- **文件搜索 | File Search** — 基于 Windows Search 快速查找本地文件。
- **在线翻译 | Translation** — 输入即翻译，支持多语言及不同翻译服务。
- **计算器 | Calculator** — 在搜索框中直接计算数学表达式。
- **网页应用 | Web Apps** — 快速搜索并打开常用网站，支持独立浏览窗口。
- **插件系统 | Plugin System** — 模块化插件架构，支持独立扩展和管理。
- **个性化设置 | Customization** — 支持主题、字体、界面效果、快捷键及插件配置。

## 🖼️ 界面预览 | Screenshots

<div align="center">

**搜索界面 | Search**

<img src="docs/screenshots/result-menu.png" alt="Search Interface" width="208">

**在线翻译 | Translation**

<img src="docs/screenshots/translation.png" alt="Translation" width="520">

**网页应用 | Web Apps**

<img src="docs/screenshots/web-result.png" alt="Web Apps" width="520">

**设置界面 | Settings**

<img src="docs/screenshots/settings.png" alt="Settings" width="520">

**插件管理 | Extensions**

<img src="docs/screenshots/plugins.png" alt="Plugin Management" width="520">

</div>

## 📥 安装 | Installation

前往 [GitHub Releases](https://github.com/ShiroWei/ShiroLauncher/releases) 下载最新版本。

下载后解压至任意目录，运行 `ShiroLauncher.exe` 即可。

Download the latest release from [GitHub Releases](https://github.com/ShiroWei/ShiroLauncher/releases).

Extract the archive to any directory and run `ShiroLauncher.exe`.

## 🏗️ 设计理念 | Design Philosophy

ShiroLauncher is built around three core principles:

**Lightweight · Native-first · Extensible**

- **轻量优先 | Lightweight by Default** — 保持低资源占用与快速响应，避免不必要的依赖和后台开销。
- **原生优先 | Native-first** — 核心功能采用 C++ / Win32 实现，在合适的场景使用 Web 技术，不为统一技术栈而牺牲性能。
- **灵活扩展 | Extensible** — 通过模块化架构和插件机制扩展功能，同时保持核心程序的简洁与独立。

**The goal is not to use the lightest technology everywhere, but to use the right technology where it makes the most sense.**

我们不追求在所有地方使用最轻量的技术，而是在合适的地方使用合适的技术。

## 🙏 鸣谢 | Acknowledgements

ShiroLauncher draws inspiration from several excellent open-source projects:

- [Microsoft PowerToys Run](https://github.com/microsoft/PowerToys) — 搜索交互与应用启动设计。
- [Wox](https://github.com/Wox-launcher/Wox) — 插件化搜索架构。
- [Visual Studio Code](https://github.com/microsoft/vscode) — 设置与扩展管理界面。
- [YYZTools](https://github.com/jearry/yyzTools) — 工具入口与网页应用体验。
- [PowerTranslator](https://github.com/N0I0C0K/PowerTranslator) — 即时翻译交互设计。

感谢这些优秀项目带来的启发。

These projects have inspired parts of ShiroLauncher. All implementations are independently developed unless otherwise stated.

## 🛠️ 开发信息 | Development

- **Language:** C++20
- **Platform:** Windows x64
- **UI:** Win32 / WebView2
- **Toolchain:** MSVC v145 / Windows SDK 10.0.26100.0

## 📄 许可证 | License

本项目采用 [MIT License](LICENSE)。

This project is licensed under the [MIT License](LICENSE).
