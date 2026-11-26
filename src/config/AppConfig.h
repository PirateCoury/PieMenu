#pragma once

// ============================================================
// AppConfig — agents.md §12 配置数据模型的 JSON 落地
// 位置：exe 同目录 config.json（便携绿色软件），
// 首次运行自动生成默认配置；--config=path 可覆盖。
// 校验失败：清晰报错 + 退出码 2，绝不静默使用半份配置。
// ============================================================

#include <QList>
#include <QString>
#include <QStringList>

struct MenuConfig {
    qreal radius = 180;       // "radius"     外半径（逻辑像素）
    qreal innerRadius = 60;   // "innerRadius" 内半径死区（逻辑像素）
    int animationMs = 200;    // "animationMs" 展开动画时长
};

struct SectorSpec {
    enum class Type { SwitchWindow, Launch, Shortcut, Media };

    Type type = Type::SwitchWindow;
    QString displayName;

    // P5（docs/14）：可选自定义色（"#RRGGBB" / "#AARRGGBB"，空 = 默认色）
    QString color;
    // P5：可选图标（仅 qrc 内置资源路径，如 ":/launch.png"）
    QString icon;

    // launch
    QString targetType;     // exe | folder | file | lnk | url
    QString target;
    QStringList args;       // 仅 exe 使用

    // shortcut（阶段4接入注入）
    QString keys;           // 如 "Ctrl+C"

    // shortcut(可选) / media(必填，决策 D3 固定绑定)
    QString targetAppId;
    QString mediaAction;    // playPause | next | previous（阶段3接入）
};

struct AppConfig {
    QString hotkey = QStringLiteral("Alt+Space");
    MenuConfig menu;
    QList<SectorSpec> sectors;

    // 解析 JSON 文件；失败返回 false 并填充 error（含路径与原因）
    static bool load(const QString &path, AppConfig *out, QString *error);

    // 生成默认配置写入 path（首次运行自动初始化）
    static bool writeDefault(const QString &path, QString *error);
};
