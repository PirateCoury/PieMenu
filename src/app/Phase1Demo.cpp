// ============================================================
// Phase1Demo 实现 — 焦点时序复用切片1/3已验证模式（agents.md §7.2）
// ============================================================

#include "Phase1Demo.h"

#include "HotkeyHost.h"
#include "platform/DpiHelper.h"
#include "platform/ForegroundTracker.h"
#include "platform/HotkeyManager.h"
#include "ui/PieMenu.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QDebug>
#include <QTimer>

namespace {

QStringList defaultSectorTitles(int n)
{
    static const QStringList pool = {
        QStringLiteral("切换窗口"), QStringLiteral("启动器"),
        QStringLiteral("复制"),     QStringLiteral("粘贴"),
        QStringLiteral("媒体控制"), QStringLiteral("收藏夹"),
        QStringLiteral("计算器"),   QStringLiteral("设置"),
    };
    QStringList out;
    for (int i = 0; i < n; ++i)
        out << (i < pool.size() ? pool.at(i)
                                : QStringLiteral("扇区 %1").arg(i + 1));
    return out;
}

// 热键降级链：Alt+Space 为产品默认，被占用时降级（阶段0切片1结论）
struct Combo {
    quint32 mods;
    quint32 vk;
    const char *label;
};

const Combo kHotkeyCandidates[] = {
    {Pk::ModAlt, Pk::VkSpace, "Alt+Space"},
    {Pk::ModControl | Pk::ModAlt, Pk::VkP, "Ctrl+Alt+P"},
    {Pk::ModControl | Pk::ModShift, Pk::VkP, "Ctrl+Shift+P"},
};

} // namespace

namespace Phase1Demo {

int run(const Options &opt)
{
    PieMenu menu;
    PieMenuConfig cfg;
    cfg.radius = opt.radius;
    cfg.innerRadius = opt.innerRadius;
    cfg.animationMs = opt.animationMs;
    menu.applyConfig(cfg);
    menu.setSectorTitles(defaultSectorTitles(opt.sectors));

    // 冷启动预热：首次弹窗的一次性开销（原生窗口创建、首帧绘制、
    // 中文字体加载）实测可达 453ms，提前到启动阶段消化，
    // 保证首次真实弹出也满足 <100ms 验收（agents.md §5）
    const int warmSide = int(opt.radius * 2 + 2);
    menu.resize(warmSide, warmSide);
    menu.winId();    // 强制提前创建原生窗口
    menu.grab();     // 离屏渲染一帧，预热绘制管线与字体

    quintptr originalFg = 0;

    // 扇区激活：阶段1只打日志，不执行任何系统动作（范围外 MUST NOT）
    QObject::connect(&menu, &PieMenu::sectorActivated, &menu,
                     [&menu](int idx) {
                         // Q7：控制台只打 index，避免中文乱码
                         qInfo() << "[phase1] sector activated:" << idx;
                         menu.closeMenu();
                     });
    QObject::connect(&menu, &PieMenu::menuClosed, &menu, [&]() {
        // agents.md §7.2：菜单关闭后把焦点还给原前台窗口
        if (originalFg)
            ForegroundTracker::activateWindow(originalFg);
        qInfo() << "[phase1] menu closed, focus restored";
        if (opt.popupNow)
            QApplication::quit();
    });

    if (opt.popupNow) {
        // 验证模式：立即在鼠标位置弹出（T2/T4 自动化自检用）
        originalFg = ForegroundTracker::foregroundWindow();
        const QPoint cur = DpiHelper::cursorPhysicalPos();
        const QPointF logical = DpiHelper::physicalToLogical(cur);

        QElapsedTimer latency;
        latency.start();
        menu.popupAt(logical);
        ForegroundTracker::activateWindow(menu.winId());
        qInfo() << "[phase1] popup latency:" << latency.elapsed() << "ms";
        qInfo() << "[phase1] cursorPhys=" << cur
                << "cursorLogical=" << logical
                << "windowTopLeft=" << menu.pos()
                << "dpr=" << menu.devicePixelRatioF();

        if (opt.timeoutMs > 0) {
            QTimer::singleShot(opt.timeoutMs, QApplication::instance(), [] {
                qInfo() << "[phase1] timeout, exiting";
                QApplication::quit();
            });
        }
        QApplication::exec();
        ForegroundTracker::activateWindow(originalFg);   // 超时退出时的兜底恢复
        return 0;
    }

    // ---- 正常模式：热键唤出，toggle 关闭，进程常驻 ----------------
    HotkeyManager mgr;
    HotkeyHost host(&mgr);
    const quintptr hostHwnd = host.winId();

    QString comboLabel;
    for (const Combo &c : kHotkeyCandidates) {
        if (mgr.registerHotkey(hostHwnd, 1, c.mods, c.vk)) {
            comboLabel = QString::fromLatin1(c.label);
            break;
        }
    }
    if (comboLabel.isEmpty()) {
        qWarning() << "[phase1] FAIL: all candidate hotkeys rejected";
        return 1;
    }
    if (comboLabel != QLatin1String("Alt+Space"))
        qWarning() << "[phase1] note: Alt+Space taken, using fallback";
    qInfo() << "[phase1] hotkey registered:" << comboLabel
            << "- press to toggle menu (Ctrl+C quits)";

    QElapsedTimer latency;
    QObject::connect(&mgr, &HotkeyManager::triggered, &mgr, [&]() {
        if (menu.isVisible()) {
            qInfo() << "[phase1] hotkey toggled -> close";
            menu.closeMenu();      // menuClosed 处理器负责恢复焦点
            return;
        }
        // agents.md §7.2 步骤1：热键唤出瞬间先记录前台窗口
        originalFg = ForegroundTracker::foregroundWindow();
        const QPoint cur = DpiHelper::cursorPhysicalPos();
        const QPointF logical = DpiHelper::physicalToLogical(cur);

        latency.restart();
        menu.popupAt(logical);
        ForegroundTracker::activateWindow(menu.winId());   // native 辅助获焦
        qInfo() << "[phase1] popup latency:" << latency.elapsed() << "ms";
    });

    QApplication::exec();
    return 0;
}

} // namespace Phase1Demo
