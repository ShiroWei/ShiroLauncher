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
- **Launch Feedback** — Optional animated loading indicator while apps start; disappears when the app window appears, controlled per plugin.
- **Steam Games** — Search and launch installed Steam games from your library.
- **WeGame Games** — Search and launch games installed in your WeGame library, including Chinese names and pinyin search.
- **File Search** — Find local files quickly with Windows Search.
- **Translation** — Translate as you type with multiple languages and providers.
- **Calculator** — Evaluate math expressions directly in the search box.
- **Web Apps** — Search and open common websites in dedicated windows.
- **Plugin System** — Modular plugin architecture for independent extensions and management.
- **Customization** — Built-in themes such as Nord, Maple, Atom, Things, and GitHub, plus fonts, motion effects, shortcuts, and plugin settings.

## 🖼️ Screenshots

<div align="center">

**Search**

<img src="docs/screenshots/search.png" alt="Search interface" width="520">

**Steam Games**

<img src="docs/screenshots/steam.png" alt="Steam game search" width="520">

**WeGame Games**

<img src="docs/screenshots/wegame.png" alt="WeGame game search" width="520">

**Translation**

<img src="docs/screenshots/translation.png" alt="Translation" width="520">

**Web Apps**

<img src="docs/screenshots/web-result.png" alt="Web Apps" width="520">

**Settings**

<img src="docs/screenshots/settings.png" alt="Settings" width="520">

**Plugins**

<img src="docs/screenshots/plugins.png" alt="Plugins" width="520">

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
- [Nord](https://www.nordtheme.com/), [Maple](https://github.com/subframe7536/vscode-theme-maple), [Atom One Dark](https://github.com/atom/one-dark-syntax) / [One Light](https://github.com/atom/one-light-syntax), [Things](https://github.com/GeeseOEST/things-theme-vsc), and [GitHub VS Code Theme](https://github.com/primer/github-vscode-theme) — Built-in theme palettes.

These projects have inspired parts of ShiroLauncher. All implementations are independently developed unless otherwise stated. Built-in theme palettes are independently mapped with attribution; see [third-party notices](THIRD_PARTY_NOTICES.md).

## 🛠️ Development

- **Language:** C++20
- **Platform:** Windows x64
- **UI:** Win32 / WebView2
- **Toolchain:** MSVC v145 / Windows SDK 10.0.26100.0

## 📄 License

This project is licensed under the [MIT License](LICENSE).
