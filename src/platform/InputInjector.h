#pragma once

// ============================================================
// InputInjector — 键盘快捷键注入（agents.md §7.4）
// 阶段0切片4：验证 "激活目标窗口 → 延迟 → SendInput" 时序。
//
// MUST 使用 SendInput，MUST NOT 使用 PostMessage(WM_KEYDOWN)
// （现代应用 / UWP / Electron 对后者不可靠）。
//
// 分层约束：对外只暴露 Qt 类型；windows.h 只在 .cpp。
// ============================================================

#include <QString>

class InputInjector
{
public:
    // 发送形如 "Ctrl+C" / "Alt+F4" 的组合键；只支持单键 + 修饰键
    static bool sendShortcut(const QString &keys);
};
