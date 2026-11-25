// ============================================================
// PieMenu — Windows 饼状效率菜单
// 当前状态：工程骨架（agents.md 第 9 节"第 0 阶段之前"）。
// 本文件只验证 "CMake + Qt6 + MSVC" 工具链可用，不含任何 UI 与系统功能。
//
// 后续接线计划（对应 agents.md 第 9 节，一次只推进一个阶段）：
//   阶段0 → src/platform/  五项技术验证切片（热键/DPI/焦点/SendInput/EnumWindows）
//   阶段1 → src/ui/        环形菜单浮层 PieMenu（禁止接入系统功能）
//   阶段2 → src/app/       窗口切换 + 启动器 + 托盘
//   阶段3 → src/platform/  SMTC 媒体控制
//   阶段4 → src/platform/  SendInput 快捷操作
// ============================================================

#include <QApplication>
#include <QDebug>

#include "appconfig.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("PieMenu"));
    QApplication::setOrganizationName(QStringLiteral("PieMenu"));
    QApplication::setApplicationVersion(QStringLiteral(PIEMENU_VERSION));

    qDebug() << "PieMenu skeleton ok | Qt" << QT_VERSION_STR << "| app" << PIEMENU_VERSION;

    // TODO(阶段0)：验证切片 —— RegisterHotKey 热键、Per-Monitor-V2 DPI 鼠标定位、
    //               前台窗口记录/交还、SendInput 时序、EnumWindows 过滤列表。
    // TODO(阶段1)：创建 PieMenu 浮层（Qt::FramelessWindowHint + Qt::WA_TranslucentBackground）。

    return 0;
}
