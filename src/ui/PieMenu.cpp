// ============================================================
// PieMenu 实现 — 行为规格见 docs/09-阶段1规格.md
// ============================================================

#include "PieMenu.h"

#include <cmath>

#include <QEasingCurve>
#include <QEvent>
#include <QFont>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPropertyAnimation>
#include <QMouseEvent>
#include <QRectF>
#include <QTimer>

namespace {

// 配色（深色半透明 + 高亮蓝，与切片3验证浮窗一致）
const QColor kSectorFill(38, 42, 50, 205);
const QColor kSectorHighlight(70, 120, 220, 235);
const QColor kHubFill(24, 26, 32, 235);
const QColor kTextBright(235, 238, 245);
const QColor kTextDim(185, 190, 200, 215);   // P4 艺术家小字

// 弹出后多少毫秒内不响应"失活自动关闭"（避免激活过程误关）
constexpr int kAutoCloseGuardMs = 200;

} // namespace

PieMenu::PieMenu(QWidget *parent)
    : QWidget(parent)
{
    // Qt::Tool 不出现在任务栏；FramelessWindowHint 无边框；
    // WA_TranslucentBackground 透明背景（agents.md §7.1 MUST）
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);            // 无按键也能收到 mouseMove（悬停高亮）
    installEventFilter(this);          // §7.1：拦截 ShortcutOverride
}

void PieMenu::applyConfig(const PieMenuConfig &config)
{
    cfg_ = config;
    if (cfg_.innerRadius >= cfg_.radius)
        cfg_.innerRadius = cfg_.radius / 3.0;   // 防御：非法配置时回归默认比例
}

void PieMenu::setSectorTitles(const QStringList &titles)
{
    titles_ = titles;
    if (highlighted_ >= titles_.size())
        highlighted_ = -1;
    update();
}

void PieMenu::setSectorColors(const QList<QColor> &colors)
{
    colors_ = colors;
    update();
}

void PieMenu::setSectorIcons(const QStringList &iconPaths)
{
    // 图标仅接受 qrc 资源（docs/14 Q8），QIcon 构建按索引缓存
    icons_ = iconPaths;
    iconCache_.clear();
    for (int i = 0; i < icons_.size(); ++i) {
        if (!icons_.at(i).isEmpty())
            iconCache_.insert(i, QIcon(icons_.at(i)));
    }
    update();
}

void PieMenu::popupAt(const QPointF &logicalCenter)
{
    const qreal side = cfg_.radius * 2 + 2;   // 1px 边距给抗锯齿描边
    resize(int(std::ceil(side)), int(std::ceil(side)));
    move(qRound(logicalCenter.x() - side / 2), qRound(logicalCenter.y() - side / 2));

    highlighted_ = -1;
    hubMessage_.clear();
    closing_ = false;
    allowAutoClose_ = false;
    // P3：中断进行中的渐隐（toggle 快速重开场景），否则其 finished
    // 回调会把刚重开的菜单隐藏掉；同时复位透明度防残留
    if (fade_)
        fade_->stop();
    setWindowOpacity(1.0);
    QTimer::singleShot(kAutoCloseGuardMs, this,
                       [this] { allowAutoClose_ = true; });

    show();
    raise();
    activateWindow();
    setFocus();
    startExpandAnimation();
}

void PieMenu::closeMenu()
{
    // 用 closing_ 标志而非 isVisible() 判断：hide() 过程中 Win32 会同步送达
    // WM_ACTIVATE（失活）→ Qt 的 WindowDeactivate → 重入本函数；
    // 此时 Qt 可见标志尚未翻转，isVisible() 守卫会被穿透，
    // 造成 menuClosed 二次发射（实测复现）
    if (closing_ || !isVisible())
        return;
    closing_ = true;
    hubMessage_.clear();
    if (expand_)
        expand_->stop();

    // P3（docs/14）：menuClosed 在渐隐开始时发射——焦点转移 /
    // 50ms SendInput 链与动画并行，时序零劣化（D2 约束）；
    // 动画结束后才真正 hide()（finishClose）
    emit menuClosed();
    startFadeOut();
}

void PieMenu::startFadeOut()
{
    // animationMs=0 时保持旧瞬时关闭行为
    const int dur = qMin(qMax(cfg_.animationMs, 0), 150);
    if (dur <= 0) {
        finishClose();
        return;
    }
    if (!fade_) {
        fade_ = new QPropertyAnimation(this, "windowOpacity", this);
        fade_->setEasingCurve(QEasingCurve::OutCubic);
        connect(fade_, &QPropertyAnimation::finished,
                this, &PieMenu::finishClose);
    }
    fade_->stop();
    fade_->setDuration(dur);
    fade_->setStartValue(1.0);
    fade_->setEndValue(0.0);
    fade_->start();
}

void PieMenu::finishClose()
{
    hide();
    setWindowOpacity(1.0);   // 复位，防下次弹出透明度残留
}

void PieMenu::warmUp()
{
    // P0（docs/14）：真实 show 一次以初始化半透明窗口的合成器管线
    // （阶段1的 winId/grab 只覆盖光栅管线，实测首次弹出仍 155-584ms）。
    // 屏幕外 + WA_ShowWithoutActivating：预热不可见且不抢焦点；
    // popupAt 的显式 activateWindow/setFocus 不受该属性影响。
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    move(-30000, -30000);
    show();
    QTimer::singleShot(50, this, [this] {
        hide();
        setAttribute(Qt::WA_ShowWithoutActivating, false);
    });
}

void PieMenu::setSectorTrack(int index, const QString &title,
                             const QString &artist, bool playing)
{
    if (index < 0)
        return;
    if (title.isEmpty() && artist.isEmpty()) {
        if (tracks_.remove(index) > 0)
            update();
        return;
    }
    SectorTrack t;
    t.title = title;
    t.artist = artist;
    t.playing = playing;
    tracks_.insert(index, t);
    update();
}

void PieMenu::clearSectorTracks()
{
    if (!tracks_.isEmpty()) {
        tracks_.clear();
        update();
    }
}

void PieMenu::showHubMessage(const QString &text, int closeAfterMs)
{
    hubMessage_ = text;
    update();
    if (closeAfterMs > 0)
        QTimer::singleShot(closeAfterMs, this, &PieMenu::closeMenu);
}

void PieMenu::setCurrentRadius(qreal r)
{
    if (!qFuzzyCompare(currentRadius_, r)) {
        currentRadius_ = r;
        update();
    }
}

void PieMenu::startExpandAnimation()
{
    if (!expand_) {
        expand_ = new QPropertyAnimation(this, "currentRadius", this);
        expand_->setEasingCurve(QEasingCurve::OutCubic);   // agents.md §7.1
    }
    expand_->stop();
    expand_->setDuration(qMax(0, cfg_.animationMs));
    expand_->setStartValue(0.0);
    expand_->setEndValue(cfg_.radius);
    expand_->start();
}

// ---------------- 几何辅助 ----------------

QPointF PieMenu::center() const
{
    return QPointF(width() / 2.0, height() / 2.0);
}

QRectF PieMenu::sectorBoundingRect(qreal outerRadius) const
{
    const QPointF c = center();
    return QRectF(c.x() - outerRadius, c.y() - outerRadius,
                  outerRadius * 2, outerRadius * 2);
}

QPointF PieMenu::compassPoint(const QPointF &c, qreal r, qreal compassDeg) const
{
    // 罗盘角：0°=12点方向、90°=3点、顺时针（Q1 决策）
    const qreal rad = qDegreesToRadians(compassDeg);
    return QPointF(c.x() + r * std::sin(rad), c.y() - r * std::cos(rad));
}

int PieMenu::sectorAt(const QPointF &pos) const
{
    const int n = titles_.size();
    if (n <= 0)
        return -1;

    const QPointF d = pos - center();
    const qreal r = std::hypot(d.x(), d.y());
    if (r < cfg_.innerRadius || r > cfg_.radius)
        return -1;   // 死区 / 圆外（验收 T3：死区不触发）

    // atan2(dx, -dy)：0°=12点、顺时针为正，规范到 [0,360)
    qreal compass = qRadiansToDegrees(std::atan2(d.x(), -d.y()));
    if (compass < 0)
        compass += 360.0;

    const qreal span = 360.0 / n;
    int idx = int(compass / span);
    if (idx >= n)
        idx = n - 1;
    return idx;
}

void PieMenu::setHighlighted(int index)
{
    if (index != highlighted_) {
        highlighted_ = index;
        update();
    }
}

void PieMenu::activate(int index)
{
    if (index < 0 || index >= titles_.size())
        return;
    emit sectorActivated(index);
}

// ---------------- 事件处理 ----------------

void PieMenu::paintEvent(QPaintEvent *)
{
    const int n = titles_.size();
    if (n <= 0 || currentRadius_ <= 0)
        return;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QPointF c = center();
    const qreal outer = currentRadius_;
    const qreal inner = cfg_.innerRadius * (currentRadius_ / cfg_.radius);
    const qreal span = 360.0 / n;

    // 扇区：浮点路径，相邻扇区共享边界顶点 + 描边同色封缝，
    // 解决高 DPI 下 drawPie 的 1px 缝隙（agents.md §11）
    for (int i = 0; i < n; ++i) {
        QColor fill = (i == highlighted_) ? kSectorHighlight : kSectorFill;
        // P5：自定义色覆盖默认色（未选中 60% alpha，选中全色）
        if (i < colors_.size() && colors_.at(i).isValid()) {
            const QColor base = colors_.at(i);
            fill = (i == highlighted_)
                       ? QColor(base.red(), base.green(), base.blue(), 235)
                       : QColor(base.red(), base.green(), base.blue(),
                                int(base.alpha() * 0.6));
        }
        QPainterPath path;
        path.moveTo(c);
        path.arcTo(sectorBoundingRect(outer), 90.0 - i * span, -span);
        path.closeSubpath();
        p.setPen(QPen(fill, 1));
        p.setBrush(fill);
        p.drawPath(path);
    }

    // 中心枢纽（内半径死区），显示当前高亮扇区标题
    p.setPen(Qt::NoPen);
    p.setBrush(kHubFill);
    p.drawEllipse(c, inner, inner);

    // 文字仅在展开完成后绘制，避免动画中文字抖动
    if (currentRadius_ + 0.5 < cfg_.radius)
        return;

    QFont f = p.font();
    f.setPointSize(9);
    p.setFont(f);
    const QFontMetrics fm = p.fontMetrics();
    const qreal rMid = (outer + inner) / 2;
    for (int i = 0; i < n; ++i) {
        const QPointF pt = compassPoint(c, rMid, (i + 0.5) * span);
        const auto trk = tracks_.constFind(i);
        const bool hasTrack = trk != tracks_.constEnd() && !trk->title.isEmpty();
        const bool hasIcon = i < icons_.size() && !icons_.at(i).isEmpty();
        p.setPen(kTextBright);
        // 有图标/曲目信息时标题让位：图标占标题上方，曲目占下方
        const int titleDy = hasTrack ? (hasIcon ? -30 : -22) : (hasIcon ? -8 : 12);
        const QString elided = fm.elidedText(titles_.at(i), Qt::ElideRight, 132);
        p.drawText(QRectF(pt - QPointF(70, qreal(titleDy)),
                          QSizeF(140, 24)),
                   Qt::AlignCenter, elided);

        if (hasIcon) {
            // P5：图标画在标题上方（16 逻辑像素，抗锯齿平滑）
            const auto it = iconCache_.constFind(i);
            if (it != iconCache_.constEnd()) {
                const QPixmap pm = it.value().pixmap(QSize(16, 16));
                if (!pm.isNull())
                    p.drawPixmap(QPointF(pt.x() - 8, pt.y() + titleDy - 20), pm);
            }
        }

        if (!hasTrack)
            continue;

        // P4（docs/14）：状态角标（矢量画）+ 曲名 + 艺术家小字
        {
            p.setPen(Qt::NoPen);
            p.setBrush(kTextBright);
            const QPointF g(pt.x() - 62, pt.y() + 8);
            if (trk->playing) {
                QPolygonF tri;
                tri << QPointF(g.x(), g.y() - 4)
                    << QPointF(g.x(), g.y() + 4)
                    << QPointF(g.x() + 7, g.y());
                p.drawPolygon(tri);
            } else {
                p.drawRoundedRect(QRectF(g.x(), g.y() - 4, 2.5, 8), 1, 1);
                p.drawRoundedRect(QRectF(g.x() + 4.5, g.y() - 4, 2.5, 8), 1, 1);
            }
        }
        QFont sf = f;
        sf.setPointSize(8);
        p.setFont(sf);
        p.setPen(kTextBright);
        const QFontMetrics sfm(p.fontMetrics());
        const QString song = sfm.elidedText(trk->title, Qt::ElideRight, 106);
        p.drawText(QRectF(pt.x() - 52, pt.y() + 2, 106, 13),
                   Qt::AlignVCenter | Qt::AlignLeft, song);
        QFont af2 = f;
        af2.setPointSize(7);
        p.setFont(af2);
        p.setPen(kTextDim);
        const QString art = QFontMetrics(af2).elidedText(trk->artist,
                                                         Qt::ElideRight, 120);
        p.drawText(QRectF(pt.x() - 60, pt.y() + 15, 120, 11),
                   Qt::AlignVCenter | Qt::AlignLeft, art);
    }

    if (!hubMessage_.isEmpty()) {
        // 反馈消息（媒体命令失败原因等）：常规字重，自动换行居中
        p.setFont(f);
        p.drawText(QRectF(c.x() - 80, c.y() - 22, 160, 44),
                   Qt::AlignCenter | Qt::TextWordWrap, hubMessage_);
        return;
    }

    QFont hf = f;
    hf.setPointSize(11);
    hf.setBold(true);
    p.setFont(hf);
    const QString hubText = (highlighted_ >= 0)
                                ? titles_.at(highlighted_)
                                : QStringLiteral("菜单");
    const QString hubElided = QFontMetrics(hf).elidedText(hubText, Qt::ElideRight, 150);
    p.drawText(QRectF(c.x() - 80, c.y() - 16, 160, 32),
               Qt::AlignCenter, hubElided);
}

void PieMenu::mouseMoveEvent(QMouseEvent *e)
{
    // 悬停高亮；死区/圆外保持原高亮（docs/09 行为规格）
    const int idx = sectorAt(e->position());
    if (idx >= 0)
        setHighlighted(idx);
    QWidget::mouseMoveEvent(e);
}

void PieMenu::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::RightButton) {
        closeMenu();
        return;
    }
    if (e->button() == Qt::LeftButton && sectorAt(e->position()) < 0) {
        // 死区 / 圆角区点击 = 取消（Q5），按下即关，手感干脆
        closeMenu();
        return;
    }
    QWidget::mousePressEvent(e);
}

void PieMenu::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        const int idx = sectorAt(e->position());
        if (idx >= 0) {
            activate(idx);   // Q2：左键抬起时命中扇区才激活
            return;
        }
    }
    QWidget::mouseReleaseEvent(e);
}

void PieMenu::keyPressEvent(QKeyEvent *e)
{
    const int n = titles_.size();
    switch (e->key()) {
    case Qt::Key_Escape:
        closeMenu();
        return;
    case Qt::Key_Right:
    case Qt::Key_Down:
        if (n > 0)
            setHighlighted((qMax(highlighted_, 0) + 1) % n);   // 顺时针
        return;
    case Qt::Key_Left:
    case Qt::Key_Up:
        if (n > 0)
            setHighlighted((qMax(highlighted_, 0) + n - 1) % n);   // 逆时针
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
        if (highlighted_ >= 0)
            activate(highlighted_);
        return;
    default:
        break;
    }

    // 数字键 1–9 直选（Q3）
    const int digit = e->key() - Qt::Key_1;
    if (digit >= 0 && digit < 9 && digit < n) {
        activate(digit);
        return;
    }
    QWidget::keyPressEvent(e);
}

bool PieMenu::event(QEvent *e)
{
    // 失活自动关闭：用户点击了别处 / Alt-Tab 走人（防护期内除外）
    if (e->type() == QEvent::WindowDeactivate) {
        if (allowAutoClose_) {
            closeMenu();
            return true;
        }
        // 防护期内失活（激活过程被干扰的边缘场景）：
        // 防护期结束仍未重新获焦则补关闭
        QTimer::singleShot(kAutoCloseGuardMs, this, [this] {
            if (isVisible() && !isActiveWindow())
                closeMenu();
        });
        return true;
    }
    return QWidget::event(e);
}

bool PieMenu::eventFilter(QObject *watched, QEvent *e)
{
    // agents.md §7.1：拦截 ShortcutOverride 并 accept，
    // 使按键不被快捷键系统吞掉，落到 keyPressEvent
    if (watched == this && e->type() == QEvent::ShortcutOverride) {
        e->accept();
        return true;
    }
    return QWidget::eventFilter(watched, e);
}
