#pragma once

// ============================================================
// PieMenu — 环形菜单控件（agents.md §7.1，阶段1）
//
// 可复用性边界（本阶段确立的分层约束）：
//   * 纯 QWidget + QPainter 自绘，不含 windows.h、不依赖 platform/
//   * 只通过信号上报用户意图，MUST NOT 自己执行任何系统动作
//   * 坐标一律 Qt 逻辑坐标（物理→逻辑换算由宿主完成）
//
// 行为规格见 docs/09-阶段1规格.md（Q1–Q7 已确认）
// ============================================================

#include <QColor>
#include <QHash>
#include <QList>
#include <QMap>
#include <QString>
#include <QWidget>

// 键名与 agents.md §12 配置 JSON 一一对应，阶段2 直接映射
struct PieMenuConfig {
    qreal radius = 180;      // "radius"     外半径（逻辑像素）
    qreal innerRadius = 60;  // "innerRadius" 内半径死区（逻辑像素）
    int animationMs = 200;   // "animationMs" 展开动画时长
};

class QPropertyAnimation;

class PieMenu : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal currentRadius READ currentRadius WRITE setCurrentRadius)

public:
    explicit PieMenu(QWidget *parent = nullptr);

    void applyConfig(const PieMenuConfig &config);
    void setSectorTitles(const QStringList &titles);

    // P5（docs/14）：扇区自定义色（与 titles 等长，空 QColor = 默认色）；
    // 只染扇区不改文字色（Q9）
    void setSectorColors(const QList<QColor> &colors);
    // P5：扇区图标（qrc 路径，与 titles 等长，空串 = 无图标）
    void setSectorIcons(const QStringList &iconPaths);

    // 在指定逻辑坐标处弹出（圆心 = 该点），启动展开动画并申请键盘焦点
    void popupAt(const QPointF &logicalCenter);
    // 关闭菜单（Esc / 激活完成 / 失活等），发出 menuClosed()
    void closeMenu();

    // 阶段 3（docs/11 §5）：在中心枢纽显示反馈文字（如媒体命令失败原因），
    // closeAfterMs 毫秒后自动关闭菜单；弹出/关闭时自动清除
    void showHubMessage(const QString &text, int closeAfterMs = 1500);

    // P0（docs/14）：启动时预热半透明窗口合成器管线，消除首次弹出冷启动延迟
    void warmUp();

    qreal currentRadius() const { return currentRadius_; }
    void setCurrentRadius(qreal r);

    int highlightedIndex() const { return highlighted_; }
    // P3：渐隐进行中（isVisible() 仍为 true，但 toggle 语义上已算关闭）
    bool isClosing() const { return closing_; }

    // P4（docs/14）：媒体扇区曲目信息；title 空 = 无会话（回退仅 displayName）
    void setSectorTrack(int index, const QString &title, const QString &artist,
                        bool playing);
    // 进入窗口选择器模式时清除（扇区索引被窗口列表复用，避免串显）
    void clearSectorTracks();

signals:
    void sectorActivated(int index);
    void menuClosed();

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    bool event(QEvent *) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QPointF center() const;
    QRectF sectorBoundingRect(qreal outerRadius) const;
    // 罗盘角 → 屏幕点：0°=12点、90°=3点、顺时针
    QPointF compassPoint(const QPointF &c, qreal r, qreal compassDeg) const;
    // 位置 → 扇区索引；-1 = 死区 / 圆外 / 无扇区
    int sectorAt(const QPointF &pos) const;
    void setHighlighted(int index);
    void activate(int index);
    void startExpandAnimation();
    void startFadeOut();
    void finishClose();

    PieMenuConfig cfg_;
    QStringList titles_;
    QList<QColor> colors_;             // P5：空 QColor = 用默认色
    QStringList icons_;                // P5：qrc 图标路径（空串 = 无）
    QHash<int, QIcon> iconCache_;      // QIcon 构建开销高，按索引缓存
    QString hubMessage_;            // 非空时 hub 显示该反馈文字（docs/11）
    struct SectorTrack {
        QString title;
        QString artist;
        bool playing = false;
    };
    QMap<int, SectorTrack> tracks_; // P4：扇区索引 → 曲目信息（docs/14）
    int highlighted_ = -1;
    qreal currentRadius_ = 0;
    bool allowAutoClose_ = false;   // 弹出后 200ms 防护期内的失活不关闭
    bool closing_ = false;          // 防止 hide() 期间 WM_ACTIVATE 重入导致二次发射
    QPropertyAnimation *expand_ = nullptr;
    QPropertyAnimation *fade_ = nullptr;   // P3：关闭渐隐（windowOpacity）
};
