# src/platform/ — 系统 API 封装层

**全项目唯一允许 `#include <windows.h>` / COM / WinRT 头文件的目录。**

| 文件（规划） | 系统能力 | 阶段 |
|---|---|---|
| HotkeyManager      | RegisterHotKey / WM_HOTKEY                  | 0 |
| DpiHelper          | GetCursorPos / GetDpiForMonitor（PMv2）      | 0 |
| ForegroundTracker  | GetForegroundWindow / SetForegroundWindow   | 0/2 |
| WindowEnumerator   | EnumWindows + 过滤规则（agents.md §7.2）     | 0/2 |
| SendInputHelper    | SendInput 组合键注入                        | 4 |
| MediaController    | WinRT SMTC 会话枚举与控制（agents.md §7.5）  | 3 |

约束：对外只暴露 Qt 风格接口（信号/槽、QString、std::optional），
把裸句柄（HWND/HRESULT/HSTRING）全部封装在内部，
其余各层永远不感知 Win32 的存在 —— 这是 UI 可测试、逻辑可替换的前提。
