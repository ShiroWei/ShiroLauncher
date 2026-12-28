# 搜索栏状态插件

ShiroLauncher 管理搜索框、主题、按键焦点和悬停切换。`plugins/header-status.dll` 提供内置的时钟和系统性能。可以在「设置 → 外观 → 搜索栏右侧显示」选择状态来源，在「设置 → 插件 → 搜索栏状态」调节时钟和性能选项。禁用或移除当前来源后，右侧会恢复为设置和关闭按钮。磁盘上的 DLL 变更在重启后生效。

## 开发新的状态插件

使用现有插件的 x64 DLL 构建方式，并包含 [PluginApi.h](../plugins/common/PluginApi.h) 与 [HeaderProviderApi.h](../plugins/common/HeaderProviderApi.h)。

1. 导出 `ShiroGetPluginV1` 返回常规插件元数据。DLL 文件名必须与插件 ID 一致。仅提供状态时，令 `prefix` 为空字符串，`query` 为 `nullptr`。
2. 导出 `ShiroGetHeaderProviderV1` 返回三个回调。`configure` 收到非空参数时复制语言和需要的布尔选项，收到空参数时暂停工作。`read` 填充最多两行并返回建议刷新间隔（毫秒），静态内容返回 `0`。`shutdown` 在宿主卸载 DLL 前停止并回收后台工作。
3. 把 DLL 放在 EXE 旁的 `plugins` 目录内，重启后从「外观」选择它。参考 [内置状态插件](../plugins/header-status/Plugin.cpp)。

不带标签的两行会按主值和辅助文本绘制。带标签的行适合简短读数，`progress` 为 `0` 到 `100` 时由宿主绘制进度条，为 `-1` 时省略进度条。回调在 UI 线程调用，硬件读取和其他耗时工作应放到插件的后台线程。宿主读取可见插件的数据，并应用当前主题和 DPI。

插件可以通过 `configure` 提供的回调读取自己的布尔配置。配置文件中的 `[PluginOptions]` 使用 `<插件 ID>.<选项名>=0` 或 `=1`，例如 `header-status.clockSeconds=1`。回调上下文只在本次 `configure` 内有效。

需要在窗口隐藏时保留低频采样的插件可以另行导出 `ShiroConfigureHeaderBackgroundV1`。宿主优先调用它，并传入状态区当前是否显示。收到空参数表示插件已停用或宿主正在退出。没有该导出的插件仍按原接口在状态区隐藏时暂停。

内置性能模式支持两行分别选择指标，保留旧设置的 CPU、GPU 和可选 GPU 温度。后台预采样默认开启，窗口隐藏时每两秒更新所选指标。可在插件设置中关闭预采样和百分比进度条。GPU 引擎频率取自当前最忙的 GPU 引擎，网络速率汇总物理有线和无线接口。传感器或性能计数器没有提供读数时，该行显示 `—`。
