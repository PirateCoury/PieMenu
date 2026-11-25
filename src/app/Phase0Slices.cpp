// ============================================================
// Phase0Slices 实现 —— agents.md 第 9 节"第 0 阶段"的五个验证切片
// 性质：技术验证，禁止产品 UI（TestFocusWindow 只是临时测试浮窗）
// 日志一律 ASCII，避免控制台编码问题
// ============================================================

#include "Phase0Slices.h"

#include "platform/DpiHelper.h"
#include "platform/ForegroundTracker.h"
#include "platform/HotkeyManager.h"
#include "platform/InputInjector.h"
#include "platform/WindowEnumerator.h"

#include <QApplication>
#include <QClipboard>
#include <QDebug>
#include <QEvent>
#include <QEventLoop>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QPainter>
#include <QScreen>
#include <QTimer>
#include <QWidget>

namespace {

// ------------------------------------------------------------
// 切片1宿主：隐藏窗口，承担 WM_HOTKEY 的接收与转发
// （不需要 Q_OBJECT：仅重写虚函数，Qt 的 moc 机制不介入）
// ------------------------------------------------------------
class HiddenHotkeyHost : public QWidget
{
public:
    explicit HiddenHotkeyHost(HotkeyManager *mgr) : mgr_(mgr) {}

protected:
    bool nativeEvent(const QByteArray &eventType, void *message,
                     qintptr *result) override
    {
        if (eventType == QByteArrayLiteral("windows_generic_MSG")
            && mgr_->handleNativeMessage(message))
            return true;
        return QWidget::nativeEvent(eventType, message, result);
    }

private:
    HotkeyManager *mgr_ = nullptr;
};

// ------------------------------------------------------------
// 切片3临时浮窗：验证无边框窗口能否可靠获得 / 交还键盘焦点
// ------------------------------------------------------------
class TestFocusWindow : public QWidget
{
public:
    TestFocusWindow()
    {
        setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setFixedSize(220, 220);
        setFocusPolicy(Qt::StrongFocus);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(70, 120, 220, 190));
        p.drawEllipse(rect());
        p.setPen(Qt::white);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("slice3\nEsc = close"));
    }

    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Escape) {
            qInfo() << "[slice3] Esc pressed -> closing";
            close();
            return;
        }
        QWidget::keyPressEvent(e);
    }

    bool event(QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::FocusIn:          qInfo() << "[slice3] FocusIn"; break;
        case QEvent::FocusOut:         qInfo() << "[slice3] FocusOut"; break;
        case QEvent::WindowActivate:   qInfo() << "[slice3] WindowActivate"; break;
        case QEvent::WindowDeactivate: qInfo() << "[slice3] WindowDeactivate"; break;
        default: break;
        }
        return QWidget::event(e);
    }
};

// ------------------------------------------------------------
// 物理像素 → Qt 逻辑坐标：按各屏 devicePixelRatio 反算
// agents.md §7.7：GetCursorPos(物理) 不得与 Qt 逻辑坐标混用
// ------------------------------------------------------------
bool physicalToLogical(const QPoint &phys, QPointF *out)
{
    for (const QScreen *s : QGuiApplication::screens()) {
        const qreal dpr = s->devicePixelRatio();
        const QRect g = s->geometry();   // Qt 逻辑坐标
        const QRectF physRect(QPointF(g.topLeft()) * dpr,
                              QSizeF(g.size()) * dpr);
        if (physRect.contains(QPointF(phys))) {
            *out = QPointF(g.topLeft())
                   + (QPointF(phys) - physRect.topLeft()) / dpr;
            return true;
        }
    }
    return false;
}

} // namespace

namespace Phase0Slices {

// ============================================================
// 切片1：全局热键 + 前台窗口记录
// ============================================================
int runSlice1Hotkey()
{
    HotkeyManager mgr;
    HiddenHotkeyHost host(&mgr);
    const quintptr hostHwnd = host.winId();   // 强制创建原生窗口

    // Alt+Space 是产品默认热键，但常被 PowerToys Run / uTools 等常驻工具
    // 全局占用；切片 1 要验证的是热键机制而非具体组合，故自动降级备选。
    struct Combo {
        quint32 mods;
        quint32 vk;
        const char *label;
    };
    const Combo candidates[] = {
        {Pk::ModAlt, Pk::VkSpace, "Alt+Space"},
        {Pk::ModControl | Pk::ModAlt, Pk::VkP, "Ctrl+Alt+P"},
        {Pk::ModControl | Pk::ModShift, Pk::VkP, "Ctrl+Shift+P"},
    };

    QString comboLabel;
    for (const Combo &c : candidates) {
        if (mgr.registerHotkey(hostHwnd, 1, c.mods, c.vk)) {
            comboLabel = QString::fromLatin1(c.label);
            break;
        }
    }
    if (comboLabel.isEmpty()) {
        qWarning() << "[slice1] FAIL: all candidate hotkeys rejected (see gle above)";
        return 1;
    }
    if (comboLabel != QLatin1String("Alt+Space")) {
        qWarning() << "[slice1] note: Alt+Space is taken by another app"
                      " (PowerToys Run / uTools / Listary?), falling back to"
                   << comboLabel;
    }
    qInfo() << "[slice1] hotkey registered:" << comboLabel;
    qInfo() << "[slice1] press it 3 times (Ctrl+C quits, 120s timeout)";

    int hits = 0;
    QObject::connect(&mgr, &HotkeyManager::triggered, &mgr, [&hits]() {
        ++hits;
        // agents.md §7.2：热键唤出瞬间 MUST 立即记录前台窗口
        const quintptr fg = ForegroundTracker::foregroundWindow();
        const WindowIdentity id = ForegroundTracker::identify(fg);
        qInfo() << "[slice1] HOTKEY #" << hits
                << "fg hwnd=0x" + QString::number(fg, 16)
                << "pid=" << id.pid
                << "proc=" << id.processName
                << "title=" << id.title;
        if (hits >= 3) {
            qInfo() << "[slice1] PASS: 3 triggers captured with foreground info";
            QApplication::quit();
        }
    });

    QTimer::singleShot(120000, QApplication::instance(), []() {
        qWarning() << "[slice1] TIMEOUT: fewer than 3 triggers in 120s";
        QApplication::quit();
    });

    QApplication::exec();
    return hits >= 3 ? 0 : 1;
}

// ============================================================
// 切片2：Per-Monitor-V2 多显示器 DPI 一致性（纯枚举，无需事件循环）
// ============================================================
int runSlice2Dpi()
{
    const QList<MonitorInfo> monitors = DpiHelper::monitors();
    qInfo() << "[slice2] Win32 monitors:" << monitors.size();
    for (int i = 0; i < monitors.size(); ++i) {
        const MonitorInfo &m = monitors.at(i);
        qInfo() << "  [" << i << "]" << m.deviceName
                << "phys=" << m.physicalGeometry
                << "dpi=" << m.dpiX
                << (m.isPrimary ? "primary" : "");
    }

    // 一致性检查：Qt 逻辑几何 × devicePixelRatio 应 ≈ Win32 物理矩形
    // 容差 2px（验收标准：误差 < 2 物理像素）
    int matched = 0;
    const auto screens = QGuiApplication::screens();
    qInfo() << "[slice2] Qt screens:" << screens.size();
    for (const QScreen *s : screens) {
        const qreal dpr = s->devicePixelRatio();
        const QRect g = s->geometry();
        const QRectF derived(QPointF(g.topLeft()) * dpr, QSizeF(g.size()) * dpr);
        qInfo() << "  " << s->name()
                << "logical=" << g
                << "dpr=" << dpr
                << "derivedPhys=" << derived;
        for (const MonitorInfo &m : monitors) {
            const QRect &p = m.physicalGeometry;
            if (qAbs(derived.left() - p.left()) <= 2
                && qAbs(derived.top() - p.top()) <= 2
                && qAbs(derived.right() - p.right()) <= 2
                && qAbs(derived.bottom() - p.bottom()) <= 2) {
                ++matched;
                break;
            }
        }
    }
    qInfo() << "[slice2] matched:" << matched << "/" << screens.size();

    // 鼠标物理坐标 → 所在显示器
    const QPoint cur = DpiHelper::cursorPhysicalPos();
    const MonitorInfo at = DpiHelper::monitorAtPhysical(cur);
    qInfo() << "[slice2] cursor phys=" << cur
            << "monitor=" << at.deviceName
            << "dpi=" << at.dpiX
            << "primary=" << at.isPrimary;
    qInfo() << "[slice2] tip: move mouse to another monitor and rerun";

    const bool pass = !monitors.isEmpty() && matched == screens.size()
                      && !at.deviceName.isEmpty();
    qInfo() << (pass ? "[slice2] PASS: Win32 and Qt monitor geometry agree"
                     : "[slice2] FAIL: monitor geometry mismatch");
    return pass ? 0 : 1;
}

// ============================================================
// 切片3：无边框浮窗获得 / 交还键盘焦点
// ============================================================
int runSlice3Focus()
{
    // agents.md §7.2 步骤1：热键唤出瞬间先记录原前台窗口
    const quintptr originalFg = ForegroundTracker::foregroundWindow();
    const WindowIdentity orig = ForegroundTracker::identify(originalFg);
    qInfo() << "[slice3] original fg pid=" << orig.pid
            << "proc=" << orig.processName
            << "title=" << orig.title;

    TestFocusWindow w;
    const QPoint cur = DpiHelper::cursorPhysicalPos();
    QPointF logical;
    if (physicalToLogical(cur, &logical)) {
        w.move(int(logical.x()) - 110, int(logical.y()) - 110);
        qInfo() << "[slice3] placed at cursor, phys=" << cur
                << "logical=" << logical;
    } else {
        qWarning() << "[slice3] cursor not on any Qt screen, phys=" << cur;
    }
    w.show();
    w.activateWindow();
    w.setFocus();
    ForegroundTracker::activateWindow(w.winId());   // native 辅助获焦

    // 800ms 后验证菜单是否拥有键盘焦点
    QTimer::singleShot(800, &w, [&w]() {
        const quintptr fg = ForegroundTracker::foregroundWindow();
        const bool fgIsMenu = fg == w.winId();
        qInfo() << "[slice3] check: hasFocus=" << w.hasFocus()
                << "fgIsMenu=" << fgIsMenu
                << "fg=0x" + QString::number(fg, 16)
                << "winId=0x" + QString::number(w.winId(), 16);
        if (w.hasFocus() && fgIsMenu) {
            qInfo() << "[slice3] PASS: floating window owns keyboard focus";
        } else {
            qWarning() << "[slice3] FAIL: focus not on menu window";
        }
        qInfo() << "[slice3] press Esc to close and restore focus (15s timeout)";
    });

    QTimer::singleShot(15000, QApplication::instance(), []() {
        qWarning() << "[slice3] TIMEOUT after 15s, closing";
        QApplication::quit();
    });

    QApplication::exec();

    // agents.md §7.2 步骤2：菜单关闭后把前台焦点还给原窗口
    if (originalFg)
        ForegroundTracker::activateWindow(originalFg);
    QEventLoop loop;
    QTimer::singleShot(300, &loop, &QEventLoop::quit);
    loop.exec();

    const quintptr fgAfter = ForegroundTracker::foregroundWindow();
    const bool pass = fgAfter == originalFg;
    if (pass) {
        qInfo() << "[slice3] PASS: original window restored to foreground";
    } else {
        qWarning() << "[slice3] FAIL: fg after restore =0x" + QString::number(fgAfter, 16)
                   << "expected =0x" + QString::number(originalFg, 16);
    }
    return pass ? 0 : 1;
}

// ============================================================
// 切片4：焦点交还 → 延迟 → SendInput 组合键
// 退出码：0 通过 / 1 注入未送达 / 2 未找到目标窗口
// ============================================================
int runSlice4SendInput(const QString &targetSubstr)
{
    // 1. 找目标窗口（进程名或标题包含，不区分大小写）
    const QList<WindowEntry> windows = WindowEnumerator::visibleTopLevelWindows();
    quintptr target = 0;
    const QString needle = targetSubstr.trimmed().toLower();
    if (!needle.isEmpty()) {
        for (const WindowEntry &e : windows) {
            if (e.identity.processName.toLower().contains(needle)
                || e.identity.title.toLower().contains(needle)) {
                target = e.hwnd;
                break;
            }
        }
    }
    if (!target) {
        qWarning() << "[slice4] exit 2: no visible window matches target=" << targetSubstr;
        qWarning() << "[slice4] hint: open Notepad, then run --slice=4 --target=notepad";
        return 2;
    }
    const WindowIdentity tid = ForegroundTracker::identify(target);
    qInfo() << "[slice4] target hwnd=0x" + QString::number(target, 16)
            << "pid=" << tid.pid
            << "proc=" << tid.processName
            << "title=" << tid.title;

    // 2. 清空剪贴板，让 Ctrl+C 的效果可验证
    QClipboard *clip = QGuiApplication::clipboard();
    clip->setText(QString());

    // 3. agents.md §7.4 时序：记录原前台 → 激活目标 → 延迟 80ms → SendInput
    const quintptr originalFg = ForegroundTracker::foregroundWindow();
    const bool activated = ForegroundTracker::activateWindow(target);
    qInfo() << "[slice4] activateWindow=" << activated
            << "fgIsTarget=" << (ForegroundTracker::foregroundWindow() == target);

    int result = 1;
    const bool isNotepad =
        tid.processName.compare(QLatin1String("notepad.exe"),
                                Qt::CaseInsensitive) == 0;
    QTimer::singleShot(80, QApplication::instance(), [&]() {
        // 发送前复核前台仍归目标所有（80ms 内可能被其它窗口抢走）
        const quintptr fgNow = ForegroundTracker::foregroundWindow();
        if (fgNow != target) {
            qWarning() << "[slice4] WARN: foreground changed before SendInput -> 0x"
                       << QString::number(fgNow, 16);
        }
        // 自播种：空文档上 Ctrl+C 不会复制任何内容（属正常行为而非注入失败），
        // 故对记事本先注入一个字符，使本切片完全自包含；其它目标仍需预置内容。
        if (isNotepad) {
            const bool seeded = InputInjector::sendShortcut(QStringLiteral("A"));
            qInfo() << "[slice4] seeded char 'A' into notepad=" << seeded;
            // 商店版记事本（WinUI）处理合成输入有延迟，等它提交后再全选，
            // 否则 Ctrl+A 选中空文档导致 Ctrl+C 无内容可复制
            QEventLoop seedWait;
            QTimer::singleShot(250, &seedWait, &QEventLoop::quit);
            seedWait.exec();
        }
        const bool sentA = InputInjector::sendShortcut(QStringLiteral("Ctrl+A"));
        QEventLoop loop;
        QTimer::singleShot(120, &loop, &QEventLoop::quit);
        loop.exec();
        const bool sentC = InputInjector::sendShortcut(QStringLiteral("Ctrl+C"));
        qInfo() << "[slice4] SendInput Ctrl+A=" << sentA << "Ctrl+C=" << sentC;

        // 4. 轮询剪贴板最多 3 秒
        bool got = false;
        for (int i = 0; i < 12 && !got; ++i) {
            QEventLoop wait;
            QTimer::singleShot(250, &wait, &QEventLoop::quit);
            wait.exec();
            got = !clip->text().isEmpty();
        }
        if (got) {
            qInfo() << "[slice4] PASS: clipboard non-empty, target received input";
            result = 0;
        } else {
            qWarning() << "[slice4] FAIL: clipboard still empty after 3s";
            qWarning() << "[slice4] hint 1: if the target had no selectable content,"
                          " Ctrl+C copies nothing - type some text in it first";
            qWarning() << "[slice4] hint 2: anti-cheat / security software may block SendInput";
        }
        QApplication::quit();
    });

    QApplication::exec();

    // 5. 恢复原前台窗口
    if (originalFg)
        ForegroundTracker::activateWindow(originalFg);
    return result;
}

// ============================================================
// 切片5：EnumWindows 过滤枚举 + SetForegroundWindow 切换
// ============================================================
int runSlice5Enum(int activateIndex)
{
    const QList<WindowEntry> windows = WindowEnumerator::visibleTopLevelWindows();
    qInfo() << "[slice5] visible top-level windows:" << windows.size();

    const int shown = qMin(windows.size(), 15);
    for (int i = 0; i < shown; ++i) {
        const WindowEntry &e = windows.at(i);
        qInfo() << "  [" << i << "] hwnd=0x" + QString::number(e.hwnd, 16)
                << "pid=" << e.identity.pid
                << "proc=" << e.identity.processName
                << "title=" << e.identity.title;
    }
    if (windows.size() > shown)
        qInfo() << "  ... and" << (windows.size() - shown) << "more";

    if (activateIndex < 0)
        return 0;

    if (activateIndex >= windows.size()) {
        qWarning() << "[slice5] exit 2: --activate index out of range:" << activateIndex
                   << "(count=" << windows.size() << ")";
        return 2;
    }

    const quintptr target = windows.at(activateIndex).hwnd;
    qInfo() << "[slice5] activating [" << activateIndex << "]";
    const bool ok = ForegroundTracker::activateWindow(target);

    QEventLoop loop;
    QTimer::singleShot(400, &loop, &QEventLoop::quit);
    loop.exec();

    const quintptr fg = ForegroundTracker::foregroundWindow();
    if (ok && fg == target) {
        qInfo() << "[slice5] PASS: target window owns foreground";
        return 0;
    }
    qWarning() << "[slice5] FAIL: fg=0x" + QString::number(fg, 16)
               << "target=0x" + QString::number(target, 16);
    return 1;
}

} // namespace Phase0Slices
