<div align="center">

<img src="docs/icon.png" alt="ShiroLauncher" width="128">

<p>简体中文 | <a href="README.md">English</a></p>

# ShiroLauncher

**一款轻量、快速、可扩展的原生 Windows 启动器**

**轻量 · 快速 · 可扩展 · 原生优先**

![Platform](https://img.shields.io/badge/Platform-Windows%20x64-blue)
![Language](https://img.shields.io/badge/Language-C%2B%2B20-blue)
![UI](https://img.shields.io/badge/UI-Win32%20%2B%20WebView2-purple)
![License](https://img.shields.io/badge/License-MIT-green)

**快速唤出 · 即时搜索 · 插件扩展 · 轻量运行**

</div>

---

## ✨ 核心功能

- **应用搜索** — 快速搜索并启动本地应用，支持中文拼音及首字母匹配。
- **启动提示** — 启动应用时显示轻量动画提示，应用窗口出现后自动消失，可按插件单独关闭。
- **Steam 游戏** — 搜索并启动 Steam 库中已安装的游戏。
- **WeGame 游戏** — 搜索并启动 WeGame 库中已安装的游戏，支持中文名、别名和拼音搜索。
- **文件搜索** — 基于 Windows Search 快速查找本地文件。
- **在线翻译** — 输入即翻译，支持多语言及不同翻译服务。
- **计算器** — 在搜索框中直接计算数学表达式。
- **网页应用** — 快速搜索并打开常用网站，支持独立浏览窗口。
- **插件系统** — 模块化插件架构，支持独立扩展和管理。

首次运行只启用应用搜索和 Microsoft Store 应用搜索。其他随包插件可在「设置 → 插件」按分类启用。
- **搜索栏状态** — 时钟和性能由独立插件提供，可以在外观设置选择其他状态来源。[状态插件开发说明](docs/header-provider.md)
- **个性化设置** — 内置 Nord、Maple、Atom、Things、GitHub 等主题，支持字体、界面效果、快捷键及插件配置。

## 🖼️ 界面预览

<div align="center">

**搜索界面**

<img src="docs/screenshots/search.zh.png" alt="搜索界面" width="520">

**Steam 游戏**

<img src="docs/screenshots/steam.zh.png" alt="Steam 游戏搜索" width="520">

**WeGame 游戏**

<img src="docs/screenshots/wegame.zh.png" alt="WeGame 游戏搜索" width="520">

**在线翻译**

<img src="docs/screenshots/translation.zh.png" alt="在线翻译" width="520">

**网页应用**

<img src="docs/screenshots/web-result.zh.png" alt="网页应用" width="520">

**设置界面**

<img src="docs/screenshots/settings.zh.png" alt="设置界面" width="520">

**插件管理**

<img src="docs/screenshots/plugins.zh.png" alt="插件管理" width="520">

</div>

## 📥 安装

前往 [GitHub Releases](https://github.com/ShiroWei/ShiroLauncher/releases) 下载最新版本。

下载后解压至任意目录，运行 `ShiroLauncher.exe` 即可。

## 🏗️ 设计理念

ShiroLauncher 围绕三个核心原则构建：

**轻量 · 原生优先 · 可扩展**

- **轻量优先 | Lightweight by Default** — 保持低资源占用与快速响应，避免不必要的依赖和后台开销。
- **原生优先 | Native-first** — 核心功能采用 C++ / Win32 实现，在合适的场景使用 Web 技术，不为统一技术栈而牺牲性能。
- **灵活扩展 | Extensible** — 通过模块化架构和插件机制扩展功能，同时保持核心程序的简洁与独立。

**目标不是在所有地方使用最轻量的技术，而是在合适的地方使用合适的技术。**

## 🙏 鸣谢

ShiroLauncher 从以下优秀开源项目中获得启发：

- [Microsoft PowerToys Run](https://github.com/microsoft/PowerToys) — 搜索交互与应用启动设计。
- [Wox](https://github.com/Wox-launcher/Wox) — 插件化搜索架构。
- [Visual Studio Code](https://github.com/microsoft/vscode) — 设置与扩展管理界面。
- [YYZTools](https://github.com/jearry/yyzTools) — 工具入口与网页应用体验。
- [PowerTranslator](https://github.com/N0I0C0K/PowerTranslator) — 即时翻译交互设计。
- [Nord](https://www.nordtheme.com/)、[Maple](https://github.com/subframe7536/vscode-theme-maple)、[Atom One Dark](https://github.com/atom/one-dark-syntax) / [One Light](https://github.com/atom/one-light-syntax)、[Things](https://github.com/GeeseOEST/things-theme-vsc)、[GitHub VS Code 主题](https://github.com/primer/github-vscode-theme) — 内置主题配色。

感谢这些优秀项目带来的启发。除另有说明外，所有实现均为独立开发。内置主题配色为独立映射并注明来源，详见[第三方声明](THIRD_PARTY_NOTICES.md)。

## 🛠️ 开发信息

- **语言：** C++20
- **平台：** Windows x64
- **界面：** Win32 / WebView2
- **工具链：** MSVC v145 / Windows SDK 10.0.26100.0

## 📄 许可证

本项目采用 [MIT License](LICENSE)。
