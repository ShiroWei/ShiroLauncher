# ShiroLauncher

ShiroLauncher 是采用 C++20 和 Win32 编写的 Windows x64 应用启动器。它在后台索引当前用户和公共开始菜单中的快捷方式，并通过 Windows Shell 打开原始快捷方式。

## 使用

从 `out\x64\Release\ShiroLauncher.exe` 启动。按 `Alt+Space` 唤出搜索条，输入后展开应用结果。用方向键选择，按 `Enter` 或双击启动。再次按快捷键或按 `Esc` 隐藏窗口。点关闭按钮退出进程。

点齿轮或按 `Ctrl+,` 打开设置。左侧 **Appearance** 管理主题和材质，**Interaction** 管理热键、失焦隐藏、隐藏时清空搜索、应用图标和登录自启。失焦隐藏、清空搜索和应用图标默认开启。点 **Save changes** 后，设置保存在 `%LOCALAPPDATA%\ShiroLauncher\Settings.ini`。

勾选 **Start ShiroLauncher when I sign in** 并保存，可在当前用户登录 Windows 后自动启动。默认关闭。自启使用勾选时运行的 EXE 路径，移动 EXE 后请重新关闭并开启此选项。

在 **Hotkey** 输入框按下新的组合键并保存。支持 Alt、Ctrl、Shift 中至少一个修饰键。新热键注册成功后立即生效。

在 **Appearance → Language** 可选择 English、简体中文、繁體中文、日本語或 한국어。首次使用跟随 Windows 显示语言，保存后记住选择。单条翻译缺失时显示英文。新增界面文案时，在 `src/Strings.h` 中提供英文和中文，暂缺的译文可以留空。

每次启动时建立内存索引，图标随后在后台加载。安装或删除应用后，可重新启动 ShiroLauncher 刷新索引。

中文应用名可用全拼或首字母搜索。例如用 `weixin`、`wei xin` 或 `wx` 查找「微信」。拼音由 Windows 自带的 ICU 生成，多音字使用系统给出的读音。缺少相应 ICU 功能的系统仍可按应用原名搜索。

## 搜索命令

- 输入 `f .codex` 按名称搜索当前 Windows 用户目录下的文件和文件夹，包含隐藏项，回车打开选中结果。后台搜索最多扫描约 1.2 秒或 10 万个条目，返回最多 40 项，精确匹配优先。目录重解析点会作为候选出现，其内容不会被递归扫描。
- 在「设置 → 外观」填写 DeepSeek API 密钥并保存。输入 `w happy` 后按回车发送原文到 DeepSeek，翻译完成后再按一次回车复制译文。默认自动中英互译，也可输入 `w happy->ja` 指定语言。支持 `zhs`、`zht`、`en`、`ja`、`ko`、`fr`、`ru`。密钥以 Windows DPAPI 加密保存在本机设置。

## 主题

内置 Light 和 Dark。要创建自定义主题，复制 [Light.ini](themes/Light.ini) 或 [Dark.ini](themes/Dark.ini)，以新文件名放到 `%LOCALAPPDATA%\ShiroLauncher\Themes`。设置里有打开该目录的按钮。文件名会出现在主题下拉列表。

`[Colors]` 中的每项使用 `#RRGGBB`，可独立修改窗口、搜索框、结果列表、选中态、空状态、副标题和按钮。省略或填写无效颜色时，使用 `[Theme]` 中 `Base=Light` 或 `Base=Dark` 的默认值。其他应用的主题需要把颜色映射到这些键。Windows 高对比度开启时，启动器使用系统配色。

设置页的 **Material** 可选 Solid（纯色）、Mica（云母）或 Acrylic（亚克力毛玻璃）。材质在设置窗口的标题栏和边缘实时预览。Mica 和 Acrylic 使用 Windows 11 22H2 或更新版本的系统背景材质。Windows 的透明效果和高对比度设置会影响实际效果。

## 构建

使用 Visual Studio 2026 C++ x64 开发工具（MSVC v145）与 Windows SDK 10.0.26100.0。在 Visual Studio 中打开 `ShiroLauncher.sln`，或在 x64 Native Tools 命令提示符运行：

```bat
msbuild ShiroLauncher.sln /t:Build /p:Configuration=Release /p:Platform=x64
```

运行需要支持每显示器 DPI 感知 V2 的 x64 Windows。Release 使用静态 MSVC CRT，运行时调用 Windows 自带组件。

## 来源

PowerToys Run 的窗口交互及 Program 插件的应用发现和启动行为是首版设计参考。本工程的实现使用 Windows 公共 API，未复制 PowerToys 源文件。[PowerToys v0.102.0](https://github.com/microsoft/PowerToys/tree/9673c84ffac3bcc55e75fbecaedcda9e7d698530/src/modules/launcher)

翻译命令的目标语种后缀和回车复制交互参考了 [PowerTranslator](https://github.com/N0I0C0K/PowerTranslator)。
