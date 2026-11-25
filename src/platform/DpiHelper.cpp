// ============================================================
// DpiHelper 实现 —— windows.h / shcore.h 只允许出现在 .cpp 中
// ============================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellscalingapi.h>   // GetDpiForMonitor / MDT_EFFECTIVE_DPI（链接 shcore）

#include "DpiHelper.h"

namespace {

bool fillMonitorInfo(HMONITOR monitor, MonitorInfo *out)
{
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info))
        return false;

    out->deviceName = QString::fromWCharArray(info.szDevice);
    out->physicalGeometry = QRect(info.rcMonitor.left, info.rcMonitor.top,
                                  info.rcMonitor.right - info.rcMonitor.left,
                                  info.rcMonitor.bottom - info.rcMonitor.top);
    out->isPrimary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;

    UINT dpiX = 96;
    UINT dpiY = 96;
    if (GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY) == S_OK) {
        out->dpiX = static_cast<int>(dpiX);
        out->dpiY = static_cast<int>(dpiY);
    }
    return true;
}

} // namespace

bool DpiHelper::ensurePerMonitorV2()
{
    // MUST 在创建任何窗口 / QApplication 之前调用（agents.md §7.7）。
    // 该 API 为 Windows 10 1703+；1607 上需要改用 manifest 声明（后续打包阶段处理）。
    return SetProcessDpiAwarenessContext(
               DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) != FALSE;
}

QList<MonitorInfo> DpiHelper::monitors()
{
    QList<MonitorInfo> result;
    // 无捕获 lambda 可隐式转换为函数指针，直接匹配 MONITORENUMPROC
    EnumDisplayMonitors(nullptr, nullptr,
        [](HMONITOR monitor, HDC, LPRECT, LPARAM lParam) -> BOOL {
            auto *list = reinterpret_cast<QList<MonitorInfo> *>(lParam);
            MonitorInfo info;
            if (fillMonitorInfo(monitor, &info))
                list->append(info);
            return TRUE; // 继续枚举下一个显示器
        },
        reinterpret_cast<LPARAM>(&result));
    return result;
}

QPoint DpiHelper::cursorPhysicalPos()
{
    POINT p{};
    if (!GetCursorPos(&p))
        return QPoint();
    return QPoint(p.x, p.y);
}

MonitorInfo DpiHelper::monitorAtPhysical(const QPoint &physicalPos)
{
    const POINT p{ physicalPos.x(), physicalPos.y() };
    const HMONITOR monitor = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST);
    MonitorInfo info;
    if (monitor && fillMonitorInfo(monitor, &info))
        return info;
    return MonitorInfo{};
}

QPointF DpiHelper::physicalToLogical(const QPoint &physicalPos)
{
    const auto screens = QGuiApplication::screens();
    for (const QScreen *s : screens) {
        const qreal dpr = s->devicePixelRatio();
        const QRect g = s->geometry();   // Qt 逻辑坐标
        const QRectF physRect(QPointF(g.topLeft()) * dpr,
                              QSizeF(g.size()) * dpr);
        if (physRect.contains(QPointF(physicalPos))) {
            return QPointF(g.topLeft())
                   + (QPointF(physicalPos) - physRect.topLeft()) / dpr;
        }
    }
    // 未落在任何 Qt 屏幕上（显示拓扑变化等）：保守回退原样返回
    return QPointF(physicalPos);
}
