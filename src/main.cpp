// ============================================================
// PieMenu — Windows 饼状效率菜单
// 当前状态：阶段2 —— 配置驱动的正式应用（docs/10-阶段2规格.md）。
// 无参数运行正式应用（exe 同目录 config.json，首次自动生成）；
// --phase1 / --slice= 保留用于阶段回归验证。
//
// 阶段路线（对应 agents.md 第 9 节，一次只推进一个阶段）：
//   阶段0 ✅ 五项技术验证切片
//   阶段1 ✅ 环形菜单控件 PieMenu
//   阶段2 ▶  窗口切换 + 启动器 + JSON 配置
//   阶段3 →  SMTC 媒体控制
//   阶段4 →  SendInput 快捷操作
// ============================================================

#include "app/MediaAction.h"
#include "app/Phase0Slices.h"
#include "app/Phase1Demo.h"
#include "app/Phase2App.h"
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
    int slice = 0;
    QString target = QStringLiteral("notepad");
    int activate = -1;
    bool phase1 = false;
    bool smtcScan = false;
    bool help = false;

    Phase1Demo::Options p1;
    Phase2App::Options p2;
    const QStringList args = QApplication::arguments();
    for (const QString &a : args) {
        if (a == QStringLiteral("--help"))
            help = true;
        else if (a.startsWith(QStringLiteral("--slice=")))
            slice = a.mid(8).toInt();
        else if (a.startsWith(QStringLiteral("--target=")))
            target = a.mid(9);
        else if (a.startsWith(QStringLiteral("--activate=")))
            activate = a.mid(11).toInt();
        else if (a == QStringLiteral("--phase1"))
            phase1 = true;
        else if (a == QStringLiteral("--smtc-scan"))
            smtcScan = true;
        else if (a == QStringLiteral("--popup-now")) {
            p1.popupNow = true;
            p2.popupNow = true;
        } else if (a.startsWith(QStringLiteral("--sectors=")))
            p1.sectors = a.mid(10).toInt();
        else if (a.startsWith(QStringLiteral("--radius=")))
            p1.radius = a.mid(9).toDouble();
        else if (a.startsWith(QStringLiteral("--inner=")))
            p1.innerRadius = a.mid(8).toDouble();
        else if (a.startsWith(QStringLiteral("--ms=")))
            p1.animationMs = a.mid(5).toInt();
        else if (a.startsWith(QStringLiteral("--config=")))
            p2.configPath = a.mid(9);
        else if (a.startsWith(QStringLiteral("--timeout="))) {
            p1.timeoutMs = a.mid(10).toInt();
            p2.timeoutMs = a.mid(10).toInt();
        }
    }

    if (help) {
        qInfo() << "PieMenu" << PIEMENU_VERSION << "| Qt" << QT_VERSION_STR;
        qInfo() << "usage:";
        qInfo() << "  PieMenu.exe            run app (config.json next to exe,";
        qInfo() << "                         auto-generated on first run)";
        qInfo() << "    --config=path        use a specific config file";
        qInfo() << "    --popup-now          pop menu immediately (testing aid)";
        qInfo() << "    --timeout=ms         auto-exit after ms (testing aid)";
        qInfo() << "    --phase1             phase-1 demo: hotkey menu, log-only sectors";
        qInfo() << "      [--sectors=8] [--radius=180] [--inner=60] [--ms=200]";
        qInfo() << "    --smtc-scan          list SMTC media sessions (appId discovery)";
        qInfo() << "    --slice=1..5         phase-0 validation slices (docs/08)";
        qInfo() << "      [--target=xxx] [--activate=N]";
        qInfo() << "note: shortcut sectors inject keys via SendInput after focus";
        qInfo() << "      transfer; anti-cheat / security software may block them";
        return 0;
    }

    if (slice != 0) {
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

    if (phase1) {
        if (p1.sectors < 1)
            p1.sectors = 1;
        if (p1.sectors > 36)
            p1.sectors = 36;
        return Phase1Demo::run(p1);
    }

    if (smtcScan)
        return MediaActions::runScanTool();

    return Phase2App::run(p2);
}
