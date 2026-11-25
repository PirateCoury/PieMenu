# AGENTS.md — Windows 饼状效率菜单（Qt/C++）

本文件是本项目的唯一需求与开发约束来源。
任何 agent 在编写代码前 MUST 先完整阅读本文件，并遵守第 10 节的工作流协议。

---

## 1. 项目概述

在 Windows 上复刻 macOS 风格的环形/饼状菜单，作为一个常驻后台的效率工具。
菜单由全局热键唤出，用于：

- 在正在运行的应用之间快速切换
- 极速启动应用、文件夹和文档
- 通过快捷键触发其他应用中的操作
- 控制音乐播放（按扇区固定绑定 Spotify / 浏览器等）

项目性质：个人学习用途，C++ / Qt 桌面开发。
视觉目标：环形浮层 + 扇区高亮 + 展开动画，强调“视觉盛宴型”体验。

---

## 2. 目标用户与场景

- 用户：单一本机用户，Windows 10 1607+ / Windows 11。
- 场景：任意应用中按热键 → 菜单在鼠标位置弹出 → 鼠标指向扇区点击或键盘导航 → 执行动作后菜单关闭，焦点回到目标窗口。

---

## 3. 范围

### 3.1 Must（MVP 必须实现）

- MUST 支持全局热键唤出 / 关闭环形菜单
- MUST 菜单在**鼠标当前位置**弹出（多显示器、混合 DPI 下定位正确）
- MUST 环形菜单支持可配置扇区数量，鼠标指向高亮，点击触发
- MUST 菜单**接受键盘焦点**，支持方向键切换扇区、Esc 关闭
- MUST 支持切换到一个已运行的窗口（带回前台焦点）
- MUST 支持启动配置好的应用 / 文件夹 / 文档 / URL
- MUST 支持媒体控制：播放/暂停、上一首、下一首
- MUST 允许为媒体扇区**固定绑定**指定应用（按 SourceAppId 匹配 SMTC 会话）

### 3.2 Should（二期）

- SHOULD 媒体扇区显示当前曲目名 / 艺术家
- SHOULD 扇区图标与自定义颜色
- SHOULD 菜单唤出 / 关闭动画
- SHOULD 托盘图标常驻与右键菜单
- SHOULD 开机自启（HKCU Run 键）

### 3.3 Out of Scope（明确不做）

- MUST NOT 实现跨平台（仅 Windows）
- MUST NOT 实现插件系统 / 脚本扩展
- MUST NOT 实现云同步
- MUST NOT 实现窗口缩略图预览
- MUST NOT 追求与 Alt+Tab 完全一致的激活历史顺序

---

## 4. 已确认的产品决策（不可擅自更改）

| 编号 | 决策 | 含义 |
|---|---|---|
| D1 | 菜单在**鼠标当前位置**唤出 | 必须做多显示器 + Per-Monitor-V2 DPI 处理 |
| D2 | 菜单**接受键盘焦点** | 所有操作前必须处理“记录前台窗口 → 菜单获焦 → 交还/转移焦点”的时序 |
| D3 | 媒体扇区**固定绑定**应用 | SMTC 按 SourceAppId 查找会话，而非只控制“当前活跃会话” |

若 agent 认为需要更改以上决策，MUST 先停下并输出变更请求，不得直接实现替代方案。

---

## 5. 验收标准

- 按下热键后菜单弹出延迟 < 100ms。
- 在 100% / 125% / 150% 缩放混排的多显示器下，菜单圆心与鼠标指针物理距离误差 < 2 物理像素。
- 8 扇区菜单下，鼠标指向扇区的命中准确率 100%，内半径死区不触发。
- 菜单弹出时能可靠获得键盘焦点；Esc 可关闭；方向键可切换高亮扇区。
- 切换到已运行窗口后，目标窗口获得前台焦点。
- 启动 `.exe` / 文件夹 / `.lnk` / `.pdf` 时行为正确（见 7.3）。
- 快捷操作：菜单关闭 → 目标窗口恢复前台 → 延迟后 SendInput，目标应用能收到组合键。
- 媒体控制：对至少一个 SMTC 注册应用（Spotify 或浏览器）生效；绑定应用无活跃会话时给出可见提示而非静默失败。

---

## 6. 技术栈与运行环境

- 语言：C++17 或以上
- 框架：Qt 6（优先）或 Qt 5.15，Widgets 模块
- 构建：CMake（优先）或 qmake
- 平台 API：Win32 API、COM、WinRT（SMTC）
- 目标系统：Windows 10 1607+ / Windows 11
- MUST NOT 引入 QML（菜单为轻量浮层，QWidget + QPainter 足够，且与 Win32 焦点配合更直接）

---

## 7. 架构与模块

### 7.1 环形菜单控件（PieMenu）

- 实现方式：`QWidget` + `QPainter` 自绘。
- 可参考开源实现 `SimonBuxx/piemenu-qt`（仅依赖 PieMenu.h/cpp），或参考 Qt5 环形菜单实战文章的扇区几何与命中算法。
- 扇区绘制：`QPainter::drawPie` 或自定义路径，每个扇区对应角度区间。
- 命中判定：`mouseMoveEvent` 中计算相对圆心的极角 → 映射扇区索引；内半径内为死区，外半径外忽略。
- 动画：`QPropertyAnimation` 驱动“当前半径”属性，150–250ms，OutCubic 缓动。
- 窗口标志：`Qt::FramelessWindowHint`，配合 `Qt::Tool` 或 `Qt::Window`（见 7.2 焦点说明），必须 `Qt::WA_TranslucentBackground`。
- 键盘：安装事件过滤器拦截 `QEvent::ShortcutOverride` 并 accept，使按键落到 `keyPressEvent`。
- 高 DPI：统一浮点坐标；根据 `devicePixelRatio` 做坐标变换，避免扇区之间 1px 缝隙。

### 7.2 窗口切换

- 枚举：`EnumWindows` + 过滤规则：
  - `IsWindowVisible(hwnd)` 为真
  - 排除 `WS_EX_TOOLWINDOW`（除非同时有 `WS_EX_APPWINDOW`）
  - 排除标题为空
  - 排除 `GetWindow(hwnd, GW_OWNER) != NULL` 的 owned 窗口
- 切换：`IsIconic` 时先 `ShowWindow(SW_RESTORE)`，再 `SetForegroundWindow`。
- 焦点时序（因决策 D2 必须遵守）：
  1. 热键唤出瞬间，MUST 立即 `GetForegroundWindow()` 记录原前台窗口，早于菜单显示。
  2. 用户选中目标后，菜单隐藏，直接 `SetForegroundWindow(targetHwnd)`（当前前台进程是菜单自身，可主动交权）。
  3. 若后续还要 SendInput，MUST 在 `SetForegroundWindow` 后延迟 30–80ms（或 `QTimer::singleShot`）再发送。
- 菜单窗口焦点：`Qt::Tool` 不自动获焦，需 `activateWindow()` + `setFocus()`，必要时 native 层 `SetForegroundWindow((HWND)winId())`。若 `Tool` 不可靠，可评估 `Qt::Popup` 或 `Qt::FramelessWindowHint | Qt::Window`，但需处理任务栏闪烁。

### 7.3 启动器

| 目标 | 方法 |
|---|---|
| `.exe` | `QProcess::startDetached(path, args)` |
| 文件夹 | `QDesktopServices::openUrl(QUrl::fromLocalFile(path))` |
| 文档（pdf/txt/mp4 等） | `QDesktopServices::openUrl(QUrl::fromLocalFile(path))` |
| `.lnk` 快捷方式 | `QDesktopServices::openUrl` 或 `ShellExecute`，MUST NOT 仅依赖 QProcess 解析 .lnk |

- 配置数据结构见第 12 节，JSON 持久化。

### 7.4 快捷操作（SendInput）

- MUST 使用 `SendInput` 注入按键，MUST NOT 使用 `PostMessage(WM_KEYDOWN)`（现代应用/UWP/Electron 不可靠）。
- 执行顺序：记录目标窗口 → 激活目标窗口 → 延迟 30–80ms → `SendInput`。
- 必须在 UI 中提示：带反作弊/安全软件的目标应用可能拦截模拟输入，属于外部约束。

### 7.5 媒体控制（SMTC）

- 使用 `GlobalSystemMediaTransportControlsSessionManager`（WinRT，Win10 1607+）。
- 流程：
  1. `CoInitializeEx` 初始化 COM（注意与 Qt 主线程 COM 模式兼容，避免重复初始化冲突）。
  2. `RequestAsync()` 获取管理器单例。
  3. `GetSessions()` 枚举会话。
  4. 按 `session.SourceAppId()` 与配置的 `targetAppId` 匹配（决策 D3）。
  5. 控制：`TryPlayAsync` / `TryPauseAsync` / `TrySkipNextAsync` / `TrySkipPreviousAsync`。
  6. 元数据：`TryGetMediaPropertiesAsync()` 获取曲名/艺术家/封面（二期）。
  7. 订阅 `MediaPropertiesChanged` / `PlaybackInfoChanged` 事件刷新 UI。
- 匹配不到会话时 MUST 显示“未找到该应用的活跃媒体会话”，MUST NOT 静默失败。
- 冷启动：SMTC 服务可能未就绪，MUST 加短暂延迟或重试，避免 `RequestAsync().get()` 崩溃。
- 浏览器多会话：MVP 取第一个匹配项；验收至少覆盖“仅 YouTube 播放时绑定 chrome.exe 的扇区可暂停/播放”。

### 7.6 全局热键与托盘

- 热键：`RegisterHotKey((HWND)winId(), id, modifiers, vk)`，在 `nativeEvent` 或事件过滤器中处理 `WM_HOTKEY`。
- 托盘：`QSystemTrayIcon`，关闭主窗口时 `ignore()` 并隐藏。
- 开机自启：`QSettings` 写 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`；图标 MUST 编译进 `.qrc`，避免开机时磁盘路径时序问题。

### 7.7 DPI 感知（全局约束）

- MUST 在创建任何窗口之前声明 Per-Monitor-V2：manifest 或 `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)`。
- 鼠标定位：`GetCursorPos`（物理像素）→ `MonitorFromPoint` → `GetDpiForMonitor` → 换算 Qt 逻辑坐标。
- MUST NOT 混用 `QScreen::availableGeometry` 与 `GetCursorPos` 的坐标系。

---

## 8. 关键实现约束（Do / Don't）

- MUST 所有涉及焦点的操作遵循：记录前台 → 菜单获焦 → 转移焦点 → 延迟 → 注入输入。
- MUST 对多显示器负坐标（副屏在主屏左侧）做正确处理。
- MUST 对 SMTC 匹配失败、热键注册失败、SendInput 被拦截给出用户可见反馈。
- MUST NOT 在未确认需求的情况下自行扩大范围。
- MUST NOT 用形容词代替验收标准；所有行为必须可测试。
- SHOULD 每个模块先写验收测试或可执行验证脚本，再写实现。

---

## 9. 分阶段交付计划

### 第 0 阶段：技术验证切片（禁止写 UI）

只验证以下 5 件事，任何一项不成立 MUST 停止并报告：

1. `RegisterHotKey` 在 Qt 应用中触发，且触发时能正确 `GetForegroundWindow()`。
2. Per-Monitor-V2 DPI 下，`GetCursorPos` 坐标与多显示器物理位置一致。
3. 一个接受焦点的无边框 Qt 窗口能可靠获得/交还键盘焦点。
4. 焦点交还后 `SetForegroundWindow` → 延迟 50ms → `SendInput(Ctrl+C)`，目标窗口能收到。
5. `EnumWindows` 过滤后窗口列表合理，`SetForegroundWindow` 切换成功。

### 第 1 阶段：环形菜单控件

独立可运行的 PieMenu 浮层：热键唤出、DPI 定位、扇区高亮、键盘导航、点击发出索引信号。此阶段 MUST NOT 接入任何系统功能。

### 第 2 阶段：切换应用 + 启动器

消费第 0 阶段的焦点记录/恢复逻辑，接入 7.2 与 7.3。

### 第 3 阶段：SMTC 媒体控制

先实现 SourceAppId 枚举与匹配，再接入控制指令与事件刷新。

### 第 4 阶段：SendInput 快捷操作

最后接入，复用已打磨的焦点时序，补充被拦截时的用户提示。

---

## 10. Agent 工作流协议（必须遵守）

1. **需求对齐阶段**：收到任务后 MUST 先复述目标、范围、非范围、假设、问题清单，MUST NOT 直接写代码。
2. **规格阶段**：MUST 先输出验收测试 / API 契约 / 数据模型，待确认后再实现。
3. **单阶段推进**：MUST 一次只做当前阶段，MUST NOT 提前实现后续阶段功能。
4. **变更控制**：任何偏离本文件的需求变更，MUST 先输出变更请求（影响范围、替代方案、风险），确认后才实现。
5. **完成定义**：一个阶段完成的标志是第 5 节对应验收标准可被验证通过，而非“代码写完”。
6. **报告格式**：每次交付 MUST 包含：做了什么、未做什么、如何验证、已知风险。

---

## 11. 风险与已知限制

- `SetForegroundWindow` 受前台锁定规则限制，跨进程切换可能被系统拒绝；依赖“菜单自身是前台进程”来交权，需在第 0 阶段验证。
- `SendInput` 可能被反作弊/安全软件拦截，无法在应用层完全规避，只能提示。
- SMTC 冷启动服务未就绪可能崩溃，必须重试。
- 高 DPI 下 `drawPie` 可能出现扇区缝隙，需浮点坐标 + devicePixelRatio 变换。
- 浏览器多标签产生多 SMTC 会话，MVP 仅取第一个匹配。

---

## 12. 配置数据模型（JSON）

```json
{
  "hotkey": "Alt+Space",
  "menu": {
    "radius": 180,
    "innerRadius": 60,
    "animationMs": 200
  },
  "sectors": [
    {
      "type": "switchWindow",
      "displayName": "切换窗口"
    },
    {
      "type": "launch",
      "displayName": "VS Code",
      "targetType": "exe",
      "target": "C:/.../Code.exe",
      "args": []
    },
    {
      "type": "launch",
      "displayName": "文档",
      "targetType": "file",
      "target": "D:/demo.pdf"
    },
    {
      "type": "shortcut",
      "displayName": "复制",
      "keys": "Ctrl+C",
      "targetAppId": "optional"
    },
    {
      "type": "media",
      "displayName": "Spotify",
      "targetAppId": "Spotify.exe",
      "action": "playPause"
    }
  ]
}
