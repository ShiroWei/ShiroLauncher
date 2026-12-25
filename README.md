<div align="center">

<img src="docs/icon.png" alt="ShiroLauncher" width="128">

<p><a href="README.zh.md">简体中文</a> | English</p>

# ShiroLauncher

**A lightweight, fast, extensible native Windows launcher**

**Lightweight · Responsive · Extensible · Native-first**

![Platform](https://img.shields.io/badge/Platform-Windows%20x64-blue)
![Language](https://img.shields.io/badge/Language-C%2B%2B20-blue)
![UI](https://img.shields.io/badge/UI-Win32%20%2B%20WebView2-purple)
![License](https://img.shields.io/badge/License-MIT-green)

**Fast Access · Instant Search · Plugin Extensibility · Low Resource Usage**

</div>

---

## ✨ Features

- **Application Search** — Search and launch local apps with Chinese pinyin and initials support.
- **File Search** — Find local files quickly with Windows Search.
- **Translation** — Translate as you type with multiple languages and providers.
- **Calculator** — Evaluate math expressions directly in the search box.
- **Web Apps** — Search and open common websites in dedicated windows.
- **Plugin System** — Modular plugin architecture for independent extensions and management.
- **Customization** — Themes, fonts, visual effects, shortcuts, and plugin settings.

## 🖼️ Screenshots

<div align="center">

**Search**

<img src="docs/screenshots/result-menu.png" alt="Search Interface" width="208">

**Translation**

<img src="docs/screenshots/translation.png" alt="Translation" width="520">

**Web Apps**

<img src="docs/screenshots/web-result.png" alt="Web Apps" width="520">

**Settings**

<img src="docs/screenshots/settings.png" alt="Settings" width="520">

**Extensions**

<img src="docs/screenshots/plugins.png" alt="Plugin Management" width="520">

</div>

## 📥 Installation

Download the latest release from [GitHub Releases](https://github.com/ShiroWei/ShiroLauncher/releases).

Extract the archive to any directory and run `ShiroLauncher.exe`.

## 🏗️ Design Philosophy

ShiroLauncher is built around three core principles:

**Lightweight · Native-first · Extensible**

- **Lightweight by Default** — Keep resource usage low and stay responsive; avoid unnecessary dependencies and background overhead.
- **Native-first** — Build core features with C++ / Win32, and use web technology where it fits without compromising performance.
- **Extensible** — Extend through a modular architecture and plugin system while keeping the core simple and independent.

**The goal is not to use the lightest technology everywhere, but to use the right technology where it makes the most sense.**

## 🙏 Acknowledgements

ShiroLauncher draws inspiration from several excellent open-source projects:

- [Microsoft PowerToys Run](https://github.com/microsoft/PowerToys) — Search interaction and app launch design.
- [Wox](https://github.com/Wox-launcher/Wox) — Plugin-based search architecture.
- [Visual Studio Code](https://github.com/microsoft/vscode) — Settings and extension management UI.
- [YYZTools](https://github.com/jearry/yyzTools) — Tool entry and web app experience.
- [PowerTranslator](https://github.com/N0I0C0K/PowerTranslator) — Instant translation interaction.

These projects have inspired parts of ShiroLauncher. All implementations are independently developed unless otherwise stated.

## 🛠️ Development

- **Language:** C++20
- **Platform:** Windows x64
- **UI:** Win32 / WebView2
- **Toolchain:** MSVC v145 / Windows SDK 10.0.26100.0

## 📄 License

This project is licensed under the [MIT License](LICENSE).
