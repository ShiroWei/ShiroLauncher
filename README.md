# ShiroLauncher

ShiroLauncher 是一个原生 Windows x64 启动器。按 `Alt + Space` 唤出，就能**搜应用、搜文件、在线翻译、打开常用网页和计算算式**。

## 搜应用

直接输入应用名，按回车打开。中文应用支持拼音和首字母，例如输入 `weixin` 或 `wx` 找微信。右键结果可以打开、以管理员身份运行、在资源管理器中定位或复制路径。

<img src="docs/screenshots/result-menu.png" alt="深色圆角右键菜单" width="208">

## 搜文件

输入 `f` 加空格和名称，例如 `f budget.xlsx`，查找 Windows Search 已索引的文件和文件夹。索引不可用或没有匹配结果时，会继续查当前 Windows 用户目录，例如 `f .codex`。回车打开选中的结果。

## 在线翻译

输入 `w happy`，停打后自动显示译文，回车复制。`w happy->ja` 可以指定译成日语。默认用免密钥的 MyMemory，也可以配置自己的 DeepSeek API 密钥。

![输入 w happy 到日语的命令后显示译文「うれしい」](docs/screenshots/translation.png)

## 打开常用网页

搜索 `ChatGPT`、`DeepSeek` 或 `monkeytype`，选中「网页应用」，回车在独立窗口打开。内置入口还包括 Claude、Gemini、豆包、通义千问、Kimi、腾讯元宝、To Do、OneNote 和 Keybr。

![搜索 Monkeytype，结果显示站点图标和网页应用标记](docs/screenshots/web-result.png)

## 界面预览

设置页采用与 VS Code 相同的搜索、分类和设置行布局，可调整主题、界面字体、动效、启动器行为和插件。更改会立即保存。

<img src="docs/screenshots/settings.png" alt="VS Code 风格设置页" width="520">

插件页按已安装列表和详情分栏显示。

<img src="docs/screenshots/plugins.png" alt="设置页的插件列表与详情" width="520">

## 使用

从 `out\x64\Release\ShiroLauncher.exe` 启动。按 `Alt+Space` 唤出搜索条，输入后展开应用结果。用方向键选择，按 `Enter` 或双击启动。再次按快捷键、按 `Esc` 或点击右上角的叉号可隐藏搜索窗口。

后台运行时会在任务栏的系统托盘显示 ShiroLauncher 图标，可能被 Windows 收在「显示隐藏的图标」里。左键打开搜索，右键可打开搜索、进入设置或退出。

拖动搜索条顶边或放大镜区域可移动窗口，靠近九个定位点时会显示落点预览。拖动左右边缘可调整宽度。位置和宽度在重新启动后继续使用。右键搜索条顶边，或从托盘进入「窗口位置」，可以选「正中」等九个位置，也可以恢复到原本偏上的默认位置。

右键应用结果，或选中结果后按 `Shift+F10`，可打开、以管理员身份运行、在资源管理器定位或复制路径。管理员运行由 Windows 处理 UAC。定位和复制优先使用快捷方式指向的现有目标，取不到时使用快捷方式路径。文件搜索结果也支持打开、定位和复制路径。菜单使用当前主题色。

点齿轮或按 `Ctrl+,` 打开设置。设置页顶部支持搜索，左侧分为 **常用设置**、**外观**、**启动器**、**字体** 和 **插件**。主题、语言、材质、动效、热键、失焦隐藏、隐藏时清空搜索、应用图标、登录自启、界面字体与字号以及插件配置都可以在这里修改；修改后自动保存到 `%LOCALAPPDATA%\ShiroLauncher\Settings.ini`，没有单独的保存按钮。

勾选 **登录 Windows 时启动 ShiroLauncher** 后，当前用户登录 Windows 时会自动启动当前版本。自启路径在每次启动和保存时都会更新为正在运行的 EXE，因此从旧版本升级或移动目录后不会继续启动旧版本。

点击 **快捷键** 后按下新的组合键即可录入。支持 Alt、Ctrl、Shift 中至少一个修饰键，F12 为 Windows 保留键。点击 **恢复默认** 可回到 `Alt + Space`。新热键注册成功后立即生效。

在 **外观 → 语言** 可选择 English、简体中文、繁體中文、日本語或 한국어。首次使用跟随 Windows 显示语言，更改后立即生效。**字体** 页可从系统已安装字体中选择界面字体，并调整字号（9–18）；设置窗口和搜索窗口都会应用。**启用动效** 控制主题切换、页面切换和控件过渡，关闭或系统开启“减少动态效果”时不会播放动画。单条翻译缺失时显示英文。新增界面文案时，在 `src/Strings.h` 中提供英文和中文，暂缺的译文可以留空。

每次启动时建立应用索引，收录开始菜单快捷方式、桌面上指向 EXE 的快捷方式，以及 Windows 已注册的打包应用。常见的卸载快捷方式会被过滤。同名桌面应用和网页入口会分别标记。安装或删除应用后，可重新启动 ShiroLauncher 刷新索引。

中文应用名可用全拼或首字母搜索。例如用 `weixin`、`wei xin` 或 `wx` 查找「微信」。拼音由 Windows 自带的 ICU 生成，多音字使用系统给出的读音。缺少相应 ICU 功能的系统仍可按应用原名搜索。

## 插件

设置页搜索支持选项名称、说明和插件名称，按 `Ctrl+F` 聚焦，`Esc` 清除搜索。左侧分类可跳到常用设置、外观、启动器、字体和插件。**插件** 页按 VS Code 扩展视图分为已安装列表和详情：选择插件后，右侧显示该插件的启用状态、唤醒词以及翻译服务等配置，不会再固定跳到同一个位置。唤醒词留空时使用默认值，输入框会用占位文字显示“默认：f”等默认项，并在说明中给出默认唤醒词；没有唤醒词的插件会显示“无唤醒词（按名称直接匹配）”。重复唤醒词会在输入框下方提示并拒绝写入，不会覆盖当前配置。单词和参数之间用空格，计算器的 `=` 可以紧接算式。

| 插件 | DLL | 搜索入口 |
| --- | --- | --- |
| 桌面应用 | `applications.dll` | 开始菜单快捷方式，支持拼音 |
| 打包应用 | `packaged-apps.dll` | Windows 注册的应用，包括 Microsoft Store 应用 |
| 文件搜索 | `files.dll` | `f 文件名` |
| 网页应用 | `web.dll` | 直接搜索站点名或别名 |
| 翻译 | `translation.dll` | `w 原文` |
| 计算器 | `calculator.dll` | `=表达式` |

EXE 旁的 `plugins/` 中每个 DLL 可以独立移除。先从托盘退出，再移除对应 DLL 或整个目录并重启。目录为空时，托盘、热键、搜索窗口、主题和设置仍可用。

内置插件的源码和构建清单位于 [plugins/](plugins/)。插件通过 [PluginApi.h](plugins/common/PluginApi.h) 导出的 `ShiroGetPluginV1` 提供元数据、搜索及可选操作。查询在后台同步执行，插件需要响应取消，并只在回调期间借用其参数。插件 ID 必须与 DLL 文件名一致。增加内置插件时，在自己的子目录中放置源码和同名构建清单，例如 `plugins/calculator/calculator.props`。宿主会加载与当前 ABI 兼容的 DLL。

当前 DLL 在宿主进程内执行，只加载可信来源的插件。进程内原生代码崩溃可能影响宿主。网页窗口由单独的进程运行。

## 搜索命令

- `> 设置` 查找设置入口，`> 主题` 可跳到外观或直接切换已有主题。`> 关机`、`> 重启` 找到对应系统操作，执行前会要求确认。

- 输入 `=1+2` 即时显示结果，按回车复制。支持 `+ - * / %`（`%` 为取余）、括号、负数和科学计数法，例如 `=1e3+2.5`。
- 次方可写 `=2^3` 或 `=pow(2,3)`。`^` 从右往左结合，且优先于一元负号。支持 `sqrt`、`abs`、`ln`（自然对数）、`log` / `log10`（以 10 为底）、`min`、`max`，以及使用弧度的 `sin`、`cos`、`tan`。例如 `=sqrt(81)+abs(-2)` 或 `=sin(pi/2)`。计算使用双精度浮点，按最多 15 位有效数字显示。

- 搜索 `todo`、`onenote`、`monkeytype` 或 `keybr`，选中标为「网页应用」的结果后按回车，会在独立的 WebView2 窗口打开。网页结果右键可复制网址。网页数据保存在 `%LOCALAPPDATA%\ShiroLauncher\WebView2`，网站登录由网站自身处理。
- AI 网页入口包括 ChatGPT、Claude、Gemini、DeepSeek、豆包、通义千问、Kimi 和腾讯元宝。网页窗口顶部提供返回、刷新、当前域名和在系统浏览器打开。首次打开前显示站点字母图标，成功读取站点 favicon 后会缓存到本机供窗口和搜索结果使用。
- `f` 在后台查询 Windows Search 的 `SystemIndex`，按文件或文件夹名称匹配，最多展示 40 项。覆盖范围由 Windows 的搜索索引设置决定。未取得索引结果时，回退到当前 Windows 用户目录的限时搜索，包含隐藏项。
- 输入 `w happy`，停打约半秒后自动翻译。译文出现后按回车复制。在「设置 → 插件 → 翻译」选择 MyMemory 或 DeepSeek。默认 [MyMemory 公开 API](https://mymemory.translated.net/doc/spec.php) 无需密钥。使用 DeepSeek 时填写 API 密钥。停打后原文会发送给当前服务，密钥以 Windows DPAPI 加密保存在本机。
- 可输入 `w happy->ja` 指定目标语种，支持 `zhs`、`zht`、`en`、`ja`、`ko`、`fr`、`ru`。MyMemory 首版根据字形识别中、日、韩文，其余按英文处理。默认英文译成简体中文，中、日、韩文译成英文。单次最多 500 个 UTF-8 字节，匿名额度由 [MyMemory](https://mymemory.translated.net/doc/usagelimits.php) 执行（每天 5,000 字符）。

## 主题

内置 Light 和 Dark。要创建自定义主题，复制 [Light.ini](themes/Light.ini) 或 [Dark.ini](themes/Dark.ini)，以新文件名放到 `%LOCALAPPDATA%\ShiroLauncher\Themes`。设置里有打开该目录的按钮。文件名会出现在主题下拉列表。

`[Colors]` 中的每项使用 `#RRGGBB`，可独立修改窗口、搜索框、结果列表、选中态、空状态、副标题和按钮。省略或填写无效颜色时，使用 `[Theme]` 中 `Base=Light` 或 `Base=Dark` 的默认值。其他应用的主题需要把颜色映射到这些键。Windows 高对比度开启时，启动器使用系统配色。

设置页的 **背景材质** 可选 Solid（纯色）、Mica（云母）或 Acrylic（亚克力毛玻璃），应用于搜索窗口。Mica 和 Acrylic 使用 Windows 11 22H2 或更新版本的系统背景材质。Windows 的透明效果和高对比度设置会影响搜索窗口的实际效果。设置页的 **启用动效** 控制主题切换和页面过渡；关闭后不播放主题与页面动效，系统“减少动态效果”开启时也会自动停用。

## 构建

使用 Visual Studio 2026 C++ x64 开发工具（MSVC v145）与 Windows SDK 10.0.26100.0。在 Visual Studio 中打开 `ShiroLauncher.sln`，或在 x64 Native Tools 命令提示符运行：

```bat
msbuild ShiroLauncher.sln /restore /p:RestorePackagesConfig=true /p:Configuration=Release /p:Platform=x64
```

运行需要支持每显示器 DPI 感知 V2 的 x64 Windows。Release 使用静态 MSVC CRT，运行时调用 Windows 自带组件。

网页窗口和设置页的 VS Code 风格界面需要 [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/#download-section)。网页窗口无法初始化时会询问是否改用默认浏览器；设置页无法使用 WebView2 时会回退到原生设置页。构建使用 NuGet 还原的 [Microsoft.Web.WebView2 1.0.4402.50](https://www.nuget.org/packages/Microsoft.Web.WebView2/1.0.4402.50) SDK，静态链接其加载器。分享时一并保留 EXE、所需的插件 DLL 和输出目录中的 `WebView2-LICENSE.txt` 和 `WebView2-NOTICE.txt`。

在独立输出目录构建纯宿主可使用 `/p:BuildPlugins=false`。发布时保留 `ShiroLauncher.exe` 与同级 `plugins/` 的相对位置，只携带需要的 DLL。

## 鸣谢与来源

当前版本的应用与托盘图标由项目维护者提供原图，经裁剪并制成多尺寸 Windows 图标。

| 项目 | 参考的设计 | 本项目的实现与许可边界 |
| --- | --- | --- |
| [PowerToys Run v0.102.0](https://github.com/microsoft/PowerToys/tree/9673c84ffac3bcc55e75fbecaedcda9e7d698530/src/modules/launcher) | 热键搜索窗口、Program 插件的应用发现和启动行为、通过 OLE DB 查询 Windows Search 的 `SystemIndex`。 | 使用 Windows 公共 API 独立实现。上游 Launcher 为 [MIT](https://github.com/microsoft/PowerToys/blob/9673c84ffac3bcc55e75fbecaedcda9e7d698530/src/modules/launcher/LICENSE)。 |
| [Wox](https://github.com/Wox-launcher/Wox) | 插件化搜索提供者和带关键词的插件入口。 | 作为设计参考，当前 DLL 接口与宿主加载机制由 ShiroLauncher 实现。Wox 当前仓库采用 GPL-3.0。 |
| [Visual Studio Code 设置与扩展编辑器](https://github.com/microsoft/vscode/blob/f5b2b95fc58245ca7c5f0b3f99eca15ae33e18fe/src/vs/workbench/contrib/preferences/browser/settingsEditor2.ts) | 顶部设置搜索、分类目录、设置行排版、字体与动效设置，以及已安装扩展的列表和详情分栏。 | ShiroLauncher 使用 Win32 宿主与 WebView2 独立实现界面与交互，未复制上游源码。上游为 [MIT](https://github.com/microsoft/vscode/blob/f5b2b95fc58245ca7c5f0b3f99eca15ae33e18fe/LICENSE.txt)。 |
| [YYZTools](https://github.com/jearry/yyzTools) | 从启动器搜索本地文件和文件夹、从独立网页窗口使用工具。网站选择参考本机安装的 `Modules/Web` 和 `Modules/AI`。 | 文件搜索用 Win32 枚举，网页窗口用微软 WebView2 SDK，均在本工程实现。网页条目使用公开站点地址，图标由 WebView2 从站点读取，未引入模块内嵌的 PNG。YYZTools 的命令面板和文件索引引擎属于专有组件，[MIT 条款仅适用于列出的开源目录](https://github.com/jearry/yyzTools/blob/ae8680e982143d8256989440c215f9344cf031fa/LICENSE)。 |
| [PowerTranslator](https://github.com/N0I0C0K/PowerTranslator/tree/c1e289ff41737d939cd9893c169e6f81f7ff52bd) | 停打后翻译、`->ja` 等目标语种后缀和回车复制。 | 停打检测、命令解析、结果展示和翻译请求均在本工程实现。上游项目为 [MIT](https://github.com/N0I0C0K/PowerTranslator/blob/c1e289ff41737d939cd9893c169e6f81f7ff52bd/LICENSE)。 |

宿主与功能的职责划分也参考了 DSH / Superagent 的设计思路。

**直接复用记录**　当前实现未引入上述项目的源码、二进制或美术素材。若以后复制或移植 MIT 代码，应记录原仓库、提交、文件、改动范围，随副本或实质性部分保留适用的版权声明和完整许可文本，并核对第三方通知。专有组件只有在取得相应授权后才能复用。

**运行依赖**　启动器使用 Windows SDK 和 Windows 系统组件，包括用于 HTTP 请求的 WinHTTP、用于 JSON 的 Windows.Data.Json 和用于本机密钥保护的 DPAPI。翻译使用 [MyMemory 公开 API](https://mymemory.translated.net/doc/spec.php) 或 [DeepSeek 官方 API](https://api-docs.deepseek.com/)，服务使用条件由提供方规定。上游源码的许可证与在线服务的使用权限各自适用。
