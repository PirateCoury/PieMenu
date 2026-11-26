// ============================================================
// Phase2App 实现 — 配置驱动 + 窗口选择器（docs/10 阶段2规格）
// ============================================================

#include "Phase2App.h"

#include "appconfig.h"   // PIEMENU_VERSION（configure_file 生成）
#include "HotkeyHost.h"
#include "HotkeyInstaller.h"
#include "MediaAction.h"
#include "SectorAction.h"
#include "config/AppConfig.h"
#include "platform/Autostart.h"
#include "platform/DpiHelper.h"
#include "platform/ForegroundTracker.h"
#include "platform/HotkeyManager.h"
#include "platform/InputInjector.h"
#include "platform/WindowEnumerator.h"
#include "ui/PieMenu.h"

#include <QAction>
#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QDebug>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QSystemTrayIcon>
#include <QTimer>

namespace {

enum class Mode { Main, Picker };

// docs/12 Q4：焦点转移后注入延迟（agents.md §7.4 30–80ms 中值）
constexpr int kInjectDelayMs = 50;

} // namespace

namespace Phase2App {

int run(const Options &opt)
{
    // ---- 1. 配置（Q2：exe 同目录 config.json，缺失则生成默认） ----
    const QString configPath = opt.configPath.isEmpty()
        ? QCoreApplication::applicationDirPath() + QStringLiteral("/config.json")
        : opt.configPath;

    AppConfig cfg;
    QString cfgError;
    if (!QFileInfo::exists(configPath)) {
        if (!AppConfig::writeDefault(configPath, &cfgError)) {
            qWarning() << "[phase2]" << cfgError;
            return 2;
        }
        qInfo() << "[phase2] default config generated:" << configPath;
    }
    if (!AppConfig::load(configPath, &cfg, &cfgError)) {
        qWarning() << "[phase2]" << cfgError;
        return 2;
    }
    qInfo() << "[phase2] config loaded:" << configPath
            << "sectors=" << cfg.sectors.size();

    // ---- 2. 菜单 + 启动预热（阶段1结论） -------------------------
    PieMenu menu;
    PieMenuConfig menuCfg;
    menuCfg.radius = cfg.menu.radius;
    menuCfg.innerRadius = cfg.menu.innerRadius;
    menuCfg.animationMs = cfg.menu.animationMs;
    menu.applyConfig(menuCfg);

    QStringList mainTitles;
    for (const SectorSpec &s : std::as_const(cfg.sectors))
        mainTitles << s.displayName;
    menu.setSectorTitles(mainTitles);

    // P5（docs/14）：扇区自定义色与图标（未配置的保持默认外观）
    QList<QColor> sectorColors;
    QStringList sectorIcons;
    for (const SectorSpec &s : std::as_const(cfg.sectors)) {
        sectorColors << (s.color.isEmpty() ? QColor() : QColor(s.color));
        sectorIcons << s.icon;
    }
    menu.setSectorColors(sectorColors);
    menu.setSectorIcons(sectorIcons);

    // 阶段3：SMTC 控制器（懒初始化，首次媒体命令才建工作线程）
    Pk::SmtcController media;

    // ---- P4 曲目监视接线（docs/14）-----------------------------
    // 数据源：trackInfoChanged → 本地缓存 → 弹出/更新时应用到扇区；
    // 监视目标：首个 media 扇区的绑定应用（MVP 单监视目标）
    int mediaSectorIdx = -1;
    QString mediaAppId;
    for (int i = 0; i < cfg.sectors.size(); ++i) {
        if (cfg.sectors.at(i).type == SectorSpec::Type::Media) {
            mediaSectorIdx = i;
            mediaAppId = cfg.sectors.at(i).targetAppId;
            break;
        }
    }
    QString trackTitle;
    QString trackArtist;
    bool trackPlaying = false;
    auto applyTrackToMenu = [&]() {
        if (mediaSectorIdx < 0)
            return;
        for (int i = 0; i < cfg.sectors.size(); ++i) {
            const SectorSpec &s = cfg.sectors.at(i);
            if (s.type == SectorSpec::Type::Media
                && QString::compare(s.targetAppId, mediaAppId,
                                    Qt::CaseInsensitive) == 0)
                menu.setSectorTrack(i, trackTitle, trackArtist, trackPlaying);
        }
    };

    const int warmSide = int(cfg.menu.radius * 2 + 2);
    menu.resize(warmSide, warmSide);
    menu.winId();    // 提前创建原生窗口
    menu.grab();     // 离屏渲染一帧，预热绘制管线与字体

    // ---- 3. 状态 -------------------------------------------------
    Mode mode = Mode::Main;
    quintptr originalFg = 0;
    bool switchedToWindow = false;   // 本轮是否已把目标窗口置前
    QPointF lastCenter;
    QList<WindowEntry> pickerEntries;
    const int pickerCount = qMax(1, cfg.sectors.size());   // Q4
    QString pendingShortcutKeys;     // docs/12 §5：非空 = 关菜单后待注入
    quintptr pendingShortcutTarget = 0;   // 0 = 注入原前台；非 0 = 先激活该 hwnd

    // ---- 4. 扇区激活 ---------------------------------------------
    QObject::connect(&menu, &PieMenu::sectorActivated, &menu,
                     [&](int idx) {
                         if (mode == Mode::Main) {
                             const SectorSpec &spec = cfg.sectors.at(idx);
                             switch (spec.type) {
                             case SectorSpec::Type::SwitchWindow:
                                 // 进入选择器（Q1 方案 B）：原地重建，不关菜单
                                 {
                                     QList<WindowEntry> wins =
                                         WindowEnumerator::visibleTopLevelWindows();
                                     if (wins.isEmpty()) {
                                         qWarning() << "[phase2] no eligible windows";
                                         menu.closeMenu();
                                         return;
                                     }
                                     if (wins.size() > pickerCount)
                                         wins = wins.mid(0, pickerCount);
                                     pickerEntries = wins;

                                     QStringList titles;
                                     for (const WindowEntry &e : std::as_const(wins))
                                         titles << e.identity.processName
                                                + QStringLiteral(" - ")
                                                + e.identity.title;

                                     mode = Mode::Picker;
                                     menu.clearSectorTracks();   // P4：索引被窗口列表复用，清曲目
                                     menu.setSectorTitles(titles);
                                     QElapsedTimer pickerLatency;
                                     pickerLatency.start();
                                     menu.popupAt(lastCenter);   // 原地重播动画
                                     ForegroundTracker::activateWindow(menu.winId());
                                     qInfo() << "[phase2] picker latency:"
                                             << pickerLatency.elapsed() << "ms";
                                 }
                                 return;
                             case SectorSpec::Type::Launch: {
                                 QString actionError;
                                 if (SectorActions::executeLaunch(spec, &actionError))
                                     qInfo() << "[phase2] launched:" << spec.displayName;
                                 else
                                     qWarning() << "[phase2] launch FAILED for"
                                                << spec.displayName << "-" << actionError;
                                 menu.closeMenu();
                                 return;
                             }
                             case SectorSpec::Type::Shortcut: {
                                 // docs/12 §3.1：targetAppId 非空时点击时
                                 // 实时解析进程名；找不到 → hub 提示不注入
                                 quintptr targetHwnd = 0;
                                 if (!spec.targetAppId.isEmpty()) {
                                     targetHwnd = WindowEnumerator::findByProcessName(
                                         spec.targetAppId);
                                     if (!targetHwnd) {
                                         qWarning() << "[phase2] shortcut target not"
                                                    << "found:" << spec.targetAppId;
                                         menu.showHubMessage(
                                             QStringLiteral("未找到目标应用窗口：%1")
                                                 .arg(spec.targetAppId),
                                             1500);
                                         return;   // 不注入；toast 1.5s 后经
                                                   // showHubMessage 定时器自动关菜单
                                     }
                                 }
                                 qInfo() << "[phase2] shortcut queued:" << spec.keys
                                         << (targetHwnd
                                                 ? "target=0x"
                                                       + QString::number(targetHwnd, 16)
                                                 : QStringLiteral("target=original fg"));
                                 pendingShortcutKeys = spec.keys;
                                 pendingShortcutTarget = targetHwnd;
                                 menu.closeMenu();   // menuClosed 负责焦点转移+调度
                                 return;
                             }
                            case SectorSpec::Type::Media:
                                // docs/11 §5：菜单保持显示，命令结果经
                                // commandFinished 反馈（ok → 关闭；失败 →
                                // hub 提示后自动关闭，MUST NOT 静默，§7.5）
                                MediaActions::executeMedia(spec, media);
                                return;
                             }
                             return;
                         }

                         // ---- Picker 模式：切换到选中窗口 ----
                         if (idx < 0 || idx >= pickerEntries.size())
                             return;
                         const WindowEntry &we = pickerEntries.at(idx);
                         const bool ok = ForegroundTracker::activateWindow(we.hwnd);
                         switchedToWindow = ok;
                         if (ok) {
                             qInfo() << "[phase2] switch -> hwnd=0x"
                                     + QString::number(we.hwnd, 16)
                                     << "pid=" << we.identity.pid
                                     << "proc=" << we.identity.processName;
                             // T-A 验收留痕：400ms 后确认前台归属
                             const quintptr target = we.hwnd;
                             QTimer::singleShot(400, QApplication::instance(),
                                                [target] {
                                                    qInfo() << "[phase2] switch verify: fgIsTarget="
                                                            << (ForegroundTracker::foregroundWindow()
                                                                == target);
                                                });
                         } else {
                             qWarning() << "[phase2] switch FAILED for hwnd=0x"
                                        + QString::number(we.hwnd, 16);
                         }
                         menu.closeMenu();
                     });

    // ---- 5. 关闭 → 焦点恢复（switchWindow 成功时留给目标） --------
    QObject::connect(&menu, &PieMenu::menuClosed, &menu, [&]() {
        if (!pendingShortcutKeys.isEmpty()) {
            // docs/12 §3.2 时序：焦点转移 → 延迟 50ms → SendInput（Q4）
            const QString keys = pendingShortcutKeys;
            const quintptr target = pendingShortcutTarget;
            const quintptr expectFg = (target != 0) ? target : originalFg;
            pendingShortcutKeys.clear();
            pendingShortcutTarget = 0;

            const bool activated = ForegroundTracker::activateWindow(expectFg);
            if (target != 0)
                qInfo() << "[phase2] shortcut target activated=" << activated
                        << "(fg stays with target)";
            else
                qInfo() << "[phase2] menu closed, focus restored";

            QTimer::singleShot(kInjectDelayMs, QApplication::instance(),
                               [keys, expectFg, &menu, &lastCenter] {
                                   // 发送前复核前台归属（50ms 内可能被抢走）
                                   const quintptr fgNow =
                                       ForegroundTracker::foregroundWindow();
                                   if (fgNow != expectFg)
                                       qWarning() << "[phase2] WARN: foreground changed"
                                                  << "before inject -> 0x"
                                                  + QString::number(fgNow, 16);
                                   const bool ok = InputInjector::sendShortcut(keys);
                                   if (ok) {
                                       qInfo() << "[phase2] injected:" << keys
                                               << "(API accepted)";
                                       return;
                                   }
                                   // docs/12 Q1：API 拒绝 → 菜单原位重现 + hub 提示
                                   qWarning() << "[phase2] inject FAILED (API):" << keys;
                                   menu.popupAt(lastCenter);
                                   menu.showHubMessage(
                                       QStringLiteral("注入被系统拒绝（可能被安全软件拦截）"),
                                       2000);
                               });
            mode = Mode::Main;
            return;
        }
        if (switchedToWindow) {
            // 目标窗口已是前台，不要再把焦点拉回原窗口
            qInfo() << "[phase2] menu closed (target owns foreground)";
            switchedToWindow = false;
        } else if (originalFg) {
            ForegroundTracker::activateWindow(originalFg);
            qInfo() << "[phase2] menu closed, focus restored";
        }
        mode = Mode::Main;   // 下次弹出回到主菜单
    });

    // ---- 5b. 媒体命令结果反馈（docs/11 §5） -----------------------
    QObject::connect(&media, &Pk::SmtcController::commandFinished, &menu,
                     [&](const QString &appId, Pk::MediaCommand cmd, bool ok,
                         const QString &error, const QString &verify) {
                         Q_UNUSED(cmd);
                         if (ok) {
                             qInfo() << "[phase2] media OK appId=" << appId
                                     << "verify="
                                     << (verify.isEmpty()
                                             ? QStringLiteral("(no event within 2s)")
                                             : verify);
                             menu.closeMenu();
                             return;
                         }
                         qWarning() << "[phase2] media FAILED appId=" << appId
                                    << "-" << error;
                         // 控制台日志保持 ASCII；用户文案在 hub 显示（中文）
                         QString userMsg;
                         if (error == QLatin1String("no-active-session"))
                             userMsg = QStringLiteral("未找到 %1 的活跃媒体会话")
                                           .arg(appId);
                         else if (error == QLatin1String("service-not-ready"))
                             userMsg = QStringLiteral("媒体服务未就绪，请稍后再试");
                         else
                             userMsg = QStringLiteral("媒体操作失败");
                         menu.showHubMessage(userMsg, 1500);
                     });

    // ---- 5c. P4 曲目推送（docs/14）--------------------------------
    // 延迟 500ms 启动监视：避开启动窗口，不影响弹出延迟验收线
    if (mediaSectorIdx >= 0) {
        QTimer::singleShot(500, QApplication::instance(), [&, appId = mediaAppId] {
            qInfo() << "[track] watching" << appId;
            media.watchSession(appId);
        });
    }
    QObject::connect(&media, &Pk::SmtcController::trackInfoChanged, &menu,
                     [&](const QString &appId, const QString &title,
                         const QString &artist, bool playing) {
                         // 控制台 ASCII（中文标题乱码为显示问题，UI 无恙）
                         qInfo() << "[track]" << appId << "playing=" << playing
                                 << "title=" << title << "artist=" << artist;
                         trackTitle = title;
                         trackArtist = artist;
                         trackPlaying = playing;
                         if (mode == Mode::Main)
                             applyTrackToMenu();
                     });

    // ---- 6. 弹出动作（热键 toggle / popup-now 共用） -------------
    QElapsedTimer latency;
    auto popupMenu = [&]() {
        // agents.md §7.2 步骤1：唤出瞬间先记录前台窗口
        originalFg = ForegroundTracker::foregroundWindow();
        switchedToWindow = false;
        mode = Mode::Main;
        pendingShortcutKeys.clear();     // 防御：新弹出前复位待注入状态
        pendingShortcutTarget = 0;
        menu.setSectorTitles(mainTitles);
        applyTrackToMenu();   // P4：主菜单弹出时恢复曲目显示
        const QPoint cur = DpiHelper::cursorPhysicalPos();
        lastCenter = DpiHelper::physicalToLogical(cur);

        latency.restart();
        menu.popupAt(lastCenter);
        ForegroundTracker::activateWindow(menu.winId());   // native 辅助获焦
        qInfo() << "[phase2] popup latency:" << latency.elapsed() << "ms";
    };

    if (opt.popupNow) {
        // 验证模式：先预热（P0）再弹出，保证首次延迟测量走热路径；
        // 80ms 自旋等待预热窗口完成首帧绘制后隐藏（> 50ms 隐藏定时器）
        menu.warmUp();
        {
            QEventLoop spin;
            QTimer::singleShot(80, &spin, &QEventLoop::quit);
            spin.exec();
        }
        popupMenu();
        qInfo() << "[phase2] cursorLogical=" << lastCenter
                << "windowTopLeft=" << menu.pos();
        if (opt.timeoutMs > 0) {
            QTimer::singleShot(opt.timeoutMs, QApplication::instance(), [] {
                qInfo() << "[phase2] timeout, exiting";
                QApplication::quit();
            });
        }
        QApplication::exec();
        ForegroundTracker::activateWindow(originalFg);   // 兕底恢复
        return 0;
    }

    // ---- 7. 热键（首选来自配置，失败降级） -----------------------
    HotkeyManager mgr;
    HotkeyHost host(&mgr);
    const quintptr hostHwnd = host.winId();

    const QString usedCombo =
        registerHotkeyWithFallback(mgr, hostHwnd, 1, cfg.hotkey);
    if (usedCombo.isEmpty()) {
        qWarning() << "[phase2] FAIL: hotkey registration failed (all candidates)";
        return 1;
    }
    qInfo() << "[phase2] hotkey:" << usedCombo
            << "- press to toggle menu (Ctrl+C quits)";

    // P0：常驻模式启动即预热，用户首次按热键走热路径（docs/14）
    menu.warmUp();
    // 验证辅助：常驻模式也支持超时自动退出（托盘/常驻烟雾测试用）
    if (opt.timeoutMs > 0) {
        QTimer::singleShot(opt.timeoutMs, QApplication::instance(), [] {
            qInfo() << "[phase2] timeout, exiting";
            QApplication::quit();
        });
    }

    QObject::connect(&mgr, &HotkeyManager::triggered, &mgr, [&]() {
        // P3：渐隐中（isClosing）也视为已关，热键可直接重开——
        // popupAt 会中断渐隐并复位透明度
        if (menu.isVisible() && !menu.isClosing()) {
            qInfo() << "[phase2] hotkey toggled -> close";
            menu.closeMenu();   // menuClosed 处理器负责恢复焦点
            return;
        }
        popupMenu();
    });

    // ---- 8. 托盘常驻（docs/14 P1）--------------------------------
    // 图标编译进 qrc（agents.md §7.6）；左键单击 = 鼠标位置唤出（与热键
    // 同一 popupMenu 路径，D1/D2 语义一致）；右键 = 上下文菜单。
    // 本应用无常驻主窗口，托盘即主入口（docs/14 Q3）；"退出"是 GUI
    // 唯一正常退出途径（发布版隐藏控制台后 Ctrl+C 不可用）。
    QSystemTrayIcon tray(QIcon(QStringLiteral(":/tray.png")));

    QMenu trayMenu;
    // 热键放进菜单首行（禁用态标题）：tooltip 受 Windows shell 悬停
    // 策略影响未必显示（docs/14 P1 验收项改为菜单标题兼看）
    QAction *aTitle = trayMenu.addAction(
        QStringLiteral("PieMenu — %1").arg(usedCombo));
    aTitle->setEnabled(false);
    trayMenu.addSeparator();
    QAction *aOpen = trayMenu.addAction(QStringLiteral("打开菜单"));
    QAction *aAuto = trayMenu.addAction(QStringLiteral("开机自启"));
    aAuto->setCheckable(true);
    QAction *aAbout = trayMenu.addAction(QStringLiteral("关于"));
    trayMenu.addSeparator();
    QAction *aQuit = trayMenu.addAction(QStringLiteral("退出"));
    tray.setContextMenu(&trayMenu);

    // 每次展开右键菜单时回显注册表真实状态（外部改动也能同步）
    QObject::connect(&trayMenu, &QMenu::aboutToShow, &trayMenu,
                     [aAuto]() { aAuto->setChecked(Autostart::isEnabled()); });
    QObject::connect(aAuto, &QAction::toggled, &trayMenu,
                     [aAuto](bool on) {
                         QString err;
                         if (!Autostart::setEnabled(on, &err)) {
                             qWarning() << "[autostart] FAILED -" << err;
                             aAuto->setChecked(!on);   // 回滚 UI
                             return;
                         }
                         qInfo() << "[autostart]"
                                 << (on ? "enabled" : "disabled");
                     });

    QObject::connect(aOpen, &QAction::triggered, &trayMenu, [&]() {
        if (!menu.isVisible() || menu.isClosing())
            // 同理延迟：在原生菜单循环内 show/activateWindow 也应等循环退出
            QTimer::singleShot(0, QApplication::instance(), [&]() {
                popupMenu();
            });
    });
    QObject::connect(aAbout, &QAction::triggered, &trayMenu, []() {
        QMessageBox::about(
            nullptr, QStringLiteral("PieMenu"),
            QStringLiteral("Windows 饼状效率菜单\nPiemenu %1\nQt %2")
                .arg(QLatin1String(PIEMENU_VERSION), QLatin1String(QT_VERSION_STR)));
    });
    // 退出必须延迟到托盘原生菜单循环结束后：Windows TrackPopupMenu
    // 有自己的消息循环，在其中直接 quit() 会让 Qt 对象在原生循环
    // 退出前被析构（实测 killTimer 跨线程警告，docs/14 P1）
    QObject::connect(aQuit, &QAction::triggered, &trayMenu, []() {
        QTimer::singleShot(0, QApplication::instance(), [] {
            QApplication::quit();
        });
    });
    QObject::connect(&tray, &QSystemTrayIcon::activated, &trayMenu,
                     [&](QSystemTrayIcon::ActivationReason reason) {
                         if (reason == QSystemTrayIcon::Trigger
                             && (!menu.isVisible() || menu.isClosing()))
                             popupMenu();
                     });
    tray.show();
    // tooltip 在 show() 之后设置（NIM_MODIFY 路径），排除时序变量；
    // Windows shell 需悬停约 1s 才显示 info tip
    tray.setToolTip(QStringLiteral("PieMenu — %1").arg(usedCombo));
    qInfo() << "[phase2] tray icon shown (left-click: popup, right-click: menu)";

    QApplication::exec();
    return 0;
}

} // namespace Phase2App
