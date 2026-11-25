#pragma once

// ============================================================
// WindowEnumerator — 顶层可见窗口枚举（agents.md §7.2）
// 阶段0切片5：验证 EnumWindows 过滤规则与 SetForegroundWindow 切换。
//
// 过滤规则（与 agents.md §7.2 一致）：
//   1. IsWindowVisible 为真
//   2. 排除 WS_EX_TOOLWINDOW（除非同时有 WS_EX_APPWINDOW）
//   3. 排除标题为空
//   4. 排除有 owner（GetWindow(GW_OWNER) != NULL）的 owned 窗口
//
// 分层约束：对外只暴露 Qt 类型；windows.h 只在 .cpp。
// ============================================================

#include <QList>

#include "ForegroundTracker.h"   // WindowIdentity

struct WindowEntry {
    quintptr hwnd = 0;
    WindowIdentity identity;
};

class WindowEnumerator
{
public:
    static QList<WindowEntry> visibleTopLevelWindows();

    // 阶段4（docs/12 §5）：按进程名精确匹配（大小写不敏感）返回第一个
    // 可见顶层窗口；0 = 无匹配（shortcut 扇区 targetAppId 解析用）
    static quintptr findByProcessName(const QString &processName);
};
