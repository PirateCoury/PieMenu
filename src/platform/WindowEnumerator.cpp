// ============================================================
// WindowEnumerator 实现 —— windows.h 只允许出现在 .cpp 中
// ============================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "WindowEnumerator.h"

namespace {

BOOL CALLBACK enumProc(HWND hwnd, LPARAM lParam)
{
    auto *list = reinterpret_cast<QList<WindowEntry> *>(lParam);

    // 1. 必须可见
    if (!IsWindowVisible(hwnd))
        return TRUE;

    // 2. 排除工具窗口（除非同时是应用窗口）
    const LONG_PTR exstyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if ((exstyle & WS_EX_TOOLWINDOW) && !(exstyle & WS_EX_APPWINDOW))
        return TRUE;

    // 3. 排除有 owner 的窗口（对话框、弹出层等）
    if (GetWindow(hwnd, GW_OWNER) != nullptr)
        return TRUE;

    // 4. 排除标题为空
    if (GetWindowTextLengthW(hwnd) <= 0)
        return TRUE;

    WindowEntry entry;
    entry.hwnd = reinterpret_cast<quintptr>(hwnd);
    entry.identity = ForegroundTracker::identify(entry.hwnd);
    list->append(entry);
    return TRUE;
}

} // namespace

QList<WindowEntry> WindowEnumerator::visibleTopLevelWindows()
{
    QList<WindowEntry> result;
    EnumWindows(enumProc, reinterpret_cast<LPARAM>(&result));
    return result;
}

quintptr WindowEnumerator::findByProcessName(const QString &processName)
{
    const QList<WindowEntry> windows = visibleTopLevelWindows();
    for (const WindowEntry &e : windows) {
        if (e.identity.processName.compare(processName, Qt::CaseInsensitive) == 0)
            return e.hwnd;
    }
    return 0;
}
