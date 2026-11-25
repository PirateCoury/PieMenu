// ============================================================
// ForegroundTracker 实现 —— windows.h / psapi.h 只允许出现在 .cpp 中
// 注意：WIN32_LEAN_AND_MEAN 会排除 psapi.h，必须单独包含
// ============================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>   // QueryFullProcessImageNameW

#include "ForegroundTracker.h"

namespace {

// 取窗口所属进程的可执行文件基名，例如 "notepad.exe"
QString processNameOf(HWND hwnd)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0)
        return QString();

    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process)
        return QString();

    WCHAR path[MAX_PATH] = {};
    DWORD size = MAX_PATH;
    QString name;
    if (QueryFullProcessImageNameW(process, 0, path, &size)) {
        const QStringView full(path, size);
        const qsizetype slash = full.lastIndexOf(u'\\');
        name = full.mid(slash + 1).toString();
    }
    CloseHandle(process);
    return name;
}

} // namespace

quintptr ForegroundTracker::foregroundWindow()
{
    return reinterpret_cast<quintptr>(GetForegroundWindow());
}

WindowIdentity ForegroundTracker::identify(quintptr hwndValue)
{
    WindowIdentity identity;
    const HWND hwnd = reinterpret_cast<HWND>(hwndValue);
    if (!IsWindow(hwnd))
        return identity;

    const int len = GetWindowTextLengthW(hwnd);
    if (len > 0) {
        QString title(static_cast<int>(len + 1), QChar(u'\0'));
        const int copied = GetWindowTextW(hwnd, reinterpret_cast<LPWSTR>(title.data()),
                                          len + 1);
        title.resize(copied > 0 ? copied : 0);
        identity.title = title;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    identity.pid = pid;
    identity.processName = processNameOf(hwnd);
    return identity;
}

bool ForegroundTracker::activateWindow(quintptr hwndValue)
{
    const HWND target = reinterpret_cast<HWND>(hwndValue);
    if (!IsWindow(target))
        return false;

    if (IsIconic(target))
        ShowWindow(target, SW_RESTORE);

    const HWND currentFg = GetForegroundWindow();
    if (currentFg == target)
        return true;

    // 前台锁定（foreground lock）规避：把调用方线程与前台窗口线程
    // 临时接入同一输入队列，使本次进程被视为前台进程，从而允许交权。
    const DWORD thisThread = GetCurrentThreadId();
    const DWORD fgThread =
        currentFg ? GetWindowThreadProcessId(currentFg, nullptr) : 0;
    const DWORD targetThread = GetWindowThreadProcessId(target, nullptr);

    bool attachedFg = false;
    bool attachedTarget = false;
    if (fgThread && fgThread != thisThread)
        attachedFg = AttachThreadInput(thisThread, fgThread, TRUE) != FALSE;
    if (targetThread && targetThread != thisThread && targetThread != fgThread)
        attachedTarget = AttachThreadInput(thisThread, targetThread, TRUE) != FALSE;

    BringWindowToTop(target);
    SetForegroundWindow(target);
    SetFocus(target);

    if (attachedTarget)
        AttachThreadInput(thisThread, targetThread, FALSE);
    if (attachedFg)
        AttachThreadInput(thisThread, fgThread, FALSE);

    return GetForegroundWindow() == target;
}
