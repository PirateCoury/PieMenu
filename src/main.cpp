// ============================================================
// PieMenu — Windows 饼状效率菜单
// 当前状态：阶段0 —— 五项技术验证切片（agents.md 第 9 节）。
// 无参数运行打印用法；--slice=N 运行对应验证切片；
// 手工验证步骤见 docs/08-阶段0验证手册.md
//
// 阶段路线（对应 agents.md 第 9 节，一次只推进一个阶段）：
//   阶段0 → src/platform/  五项技术验证切片（热键/DPI/焦点/SendInput/EnumWindows）
//   阶段1 → src/ui/        环形菜单浮层 PieMenu（禁止接入系统功能）
//   阶段2 → src/app/       窗口切换 + 启动器 + 托盘
//   阶段3 → src/platform/  SMTC 媒体控制
//   阶段4 → src/platform/  SendInput 快捷操作
// ============================================================

#include "app/Phase0Slices.h"
#include "app/Phase1Demo.h"
#include "platform/DpiHelper.h"

#include <QApplication>
#include <QDebug>
#include <QStringList>

#include "appconfig.h"

int main(int argc, char *argv[])
{
    // agents.md §7.7：MUST 在创建任何窗口之前声明 Per-Monitor-V2
    DpiHelper::ensurePerMonitorV2();

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("PieMenu"));
    QApplication::setOrganizationName(QStringLiteral("PieMenu"));
    QApplication::setApplicationVersion(QStringLiteral(PIEMENU_VERSION));

    // ---- 参数解析 ------------------------------------------------
    // 切片验证：--slice=N / --target=xxx / --activate=N
    // 阶段1演示：--phase1 [--popup-now] [--sectors=N] [--radius=N]
    //                    [--inner=N] [--ms=N] [--timeout=ms]
    int slice = 0;
    QString target = QStringLiteral("notepad");
    int activate = -1;

    Phase1Demo::Options p1;
    bool phase1 = false;
    const QStringList args = QApplication::arguments();
    for (const QString &a : args) {
        if (a.startsWith(QStringLiteral("--slice=")))
            slice = a.mid(8).toInt();
        else if (a.startsWith(QStringLiteral("--target=")))
            target = a.mid(9);
        else if (a.startsWith(QStringLiteral("--activate=")))
            activate = a.mid(11).toInt();
        else if (a == QStringLiteral("--phase1"))
            phase1 = true;
        else if (a == QStringLiteral("--popup-now"))
            p1.popupNow = true;
        else if (a.startsWith(QStringLiteral("--sectors=")))
            p1.sectors = a.mid(10).toInt();
        else if (a.startsWith(QStringLiteral("--radius=")))
            p1.radius = a.mid(9).toDouble();
        else if (a.startsWith(QStringLiteral("--inner=")))
            p1.innerRadius = a.mid(8).toDouble();
        else if (a.startsWith(QStringLiteral("--ms=")))
            p1.animationMs = a.mid(5).toInt();
        else if (a.startsWith(QStringLiteral("--timeout=")))
            p1.timeoutMs = a.mid(10).toInt();
    }

    if (phase1) {
        if (p1.sectors < 1) p1.sectors = 1;
        if (p1.sectors > 36) p1.sectors = 36;
        return Phase1Demo::run(p1);
    }

    if (slice == 0) {
        qInfo() << "PieMenu phase-0 validation runner | Qt" << QT_VERSION_STR
                << "| app" << PIEMENU_VERSION;
        qInfo() << "usage:";
        qInfo() << "  PieMenu.exe --slice=1    RegisterHotKey + foreground capture";
        qInfo() << "  PieMenu.exe --slice=2    multi-monitor DPI consistency";
        qInfo() << "  PieMenu.exe --slice=3    frameless floating window focus";
        qInfo() << "  PieMenu.exe --slice=4 [--target=notepad]  SendInput Ctrl+A/Ctrl+C";
        qInfo() << "  PieMenu.exe --slice=5 [--activate=N]      EnumWindows list / activate";
        qInfo() << "  PieMenu.exe --phase1   pie menu demo (hotkey toggle)";
        qInfo() << "     [--popup-now] [--sectors=8] [--radius=180] [--inner=60]";
        qInfo() << "     [--ms=200] [--timeout=8000]";
        return 0;
    }

    switch (slice) {
    case 1: return Phase0Slices::runSlice1Hotkey();
    case 2: return Phase0Slices::runSlice2Dpi();
    case 3: return Phase0Slices::runSlice3Focus();
    case 4: return Phase0Slices::runSlice4SendInput(target);
    case 5: return Phase0Slices::runSlice5Enum(activate);
    default:
        qWarning() << "unknown --slice=" << slice << "(valid: 1..5)";
        return 2;
    }
}
