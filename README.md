# ShiroLauncher

ShiroLauncher 是采用 C++20 和 Win32 编写的 Windows x64 应用启动器。它在后台索引当前用户和公共开始菜单中的快捷方式，并通过 Windows Shell 打开原始快捷方式。

## 使用

从 `out\x64\Release\ShiroLauncher.exe` 启动。进程在后台等待 `Alt+Shift+Space`。再次按快捷键或按 `Esc` 隐藏窗口。用方向键选择结果，按 `Enter` 或双击启动应用。点窗口关闭按钮退出进程。

首版在每次启动时建立内存索引。安装或删除应用后，可重新启动 ShiroLauncher 刷新索引。

## 构建

使用 Visual Studio 2026 C++ x64 开发工具（MSVC v145）与 Windows SDK 10.0.26100.0。在 Visual Studio 中打开 `ShiroLauncher.sln`，或在 x64 Native Tools 命令提示符运行：

```bat
msbuild ShiroLauncher.sln /t:Build /p:Configuration=Release /p:Platform=x64
```

运行需要支持每显示器 DPI 感知 V2 的 x64 Windows。Release 使用静态 MSVC CRT，运行时调用 Windows 自带组件。

## 来源

PowerToys Run 的窗口交互及 Program 插件的应用发现和启动行为是首版设计参考。本工程的实现使用 Windows 公共 API，未复制 PowerToys 源文件。[PowerToys v0.102.0](https://github.com/microsoft/PowerToys/tree/9673c84ffac3bcc55e75fbecaedcda9e7d698530/src/modules/launcher)
