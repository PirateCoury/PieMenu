#pragma once

// ============================================================
// ForegroundTracker — 前台窗口记录 / 识别 / 激活（agents.md §7.2）
// 阶段0切片1/3/4/5 共用的焦点时序基础设施：
//   记录前台 → 菜单获焦 → 转移焦点 → 延迟 → 注入输入
//
// 分层约束：对外只暴露 Qt 类型（quintptr 代替 HWND）；
// windows.h / psapi.h 只在 .cpp。
// ============================================================

#include <QString>
#include <QtGlobal>

struct WindowIdentity {
    QString title;         // GetWindowTextW
    QString processName;   // 可执行文件基名，例如 notepad.exe
    quint64 pid = 0;       // 进程 ID；窗口无效时为 0
};

class ForegroundTracker
{
public:
    // 当前前台窗口的原生句柄（GetForegroundWindow）；无前台时返回 0
    static quintptr foregroundWindow();

    // 识别窗口：标题、所属进程名、PID
    static WindowIdentity identify(quintptr hwndValue);

    // 把目标窗口带回前台焦点（agents.md §7.2）：
    // 最小化先还原；用 AttachThreadInput 辅助 SetForegroundWindow 突破前台锁。
    static bool activateWindow(quintptr hwndValue);
};
