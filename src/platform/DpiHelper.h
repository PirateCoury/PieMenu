#pragma once

// ============================================================
// DpiHelper — Per-Monitor-V2 DPI 验证辅助（agents.md §7.7）
// 阶段0切片2：验证 Win32 物理坐标与 "Qt 逻辑坐标 × devicePixelRatio"
// 在多显示器（含混合缩放、负坐标副屏）下一致。
//
// 分层约束：对外只暴露 Qt 类型；windows.h / shcore.h 只在 .cpp。
// ============================================================

#include <QGuiApplication>
#include <QList>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QScreen>
#include <QString>

struct MonitorInfo {
    QString deviceName;        // Win32 显示器设备名，例如 \\.\DISPLAY1
    QRect physicalGeometry;    // 物理像素矩形（Win32 rcMonitor）
    int dpiX = 96;
    int dpiY = 96;
    bool isPrimary = false;
};

class DpiHelper
{
public:
    // 创建任何窗口之前调用：声明 Per-Monitor-V2 DPI 感知（agents.md §7.7 MUST）
    static bool ensurePerMonitorV2();

    // 枚举所有显示器（物理信息来自 Win32，而非 Qt）
    static QList<MonitorInfo> monitors();

    // GetCursorPos 的物理像素坐标（agents.md：不得与 Qt 逻辑坐标系混用）
    static QPoint cursorPhysicalPos();

    // 物理坐标 → 所在显示器（MONITOR_DEFAULTTONEAREST 语义）
    static MonitorInfo monitorAtPhysical(const QPoint &physicalPos);

    // 物理像素 → Qt 逻辑坐标：按各屏 devicePixelRatio 反算。
    // 未落在任何 Qt 屏幕上时保守回退：原样返回。
    static QPointF physicalToLogical(const QPoint &physicalPos);
};
