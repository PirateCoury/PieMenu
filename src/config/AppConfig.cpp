// ============================================================
// AppConfig 实现 — 严格校验（agents.md §12 数据模型 + docs/10 规格）
// ============================================================

#include "AppConfig.h"

#include "platform/HotkeyManager.h"   // Pk::parseCombo（keys 语法校验）

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace {

bool typeFromString(const QString &s, SectorSpec::Type *out)
{
    if (s == QLatin1String("switchWindow")) {
        *out = SectorSpec::Type::SwitchWindow;
        return true;
    }
    if (s == QLatin1String("launch")) {
        *out = SectorSpec::Type::Launch;
        return true;
    }
    if (s == QLatin1String("shortcut")) {
        *out = SectorSpec::Type::Shortcut;
        return true;
    }
    if (s == QLatin1String("media")) {
        *out = SectorSpec::Type::Media;
        return true;
    }
    return false;
}

bool isLaunchTargetType(const QString &s)
{
    return s == QLatin1String("exe") || s == QLatin1String("folder")
           || s == QLatin1String("file") || s == QLatin1String("lnk")
           || s == QLatin1String("url");
}

QString badField(const QString &path, int index, const char *field)
{
    return QStringLiteral("config %1: sectors[%2] %3 invalid")
        .arg(path, QString::number(index), QString::fromLatin1(field));
}

} // namespace

bool AppConfig::load(const QString &path, AppConfig *out, QString *error)
{
    const auto fail = [error](const QString &msg) {
        if (error)
            *error = msg;
        return false;
    };

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("config: cannot open %1").arg(path));

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject())
        return fail(QStringLiteral("config %1: root must be a JSON object").arg(path));
    const QJsonObject root = doc.object();

    AppConfig result;
    result.hotkey = root.value(QLatin1String("hotkey")).toString(
        QStringLiteral("Alt+Space"));

    const QJsonObject menuObj = root.value(QLatin1String("menu")).toObject();
    result.menu.radius = menuObj.value(QLatin1String("radius")).toDouble(180);
    result.menu.innerRadius =
        menuObj.value(QLatin1String("innerRadius")).toDouble(60);
    result.menu.animationMs =
        menuObj.value(QLatin1String("animationMs")).toInt(200);
    if (result.menu.radius <= 0)
        return fail(QStringLiteral("config %1: menu.radius must be > 0").arg(path));
    if (result.menu.innerRadius < 0 || result.menu.innerRadius >= result.menu.radius)
        return fail(QStringLiteral("config %1: menu.innerRadius must be in [0, radius)")
                        .arg(path));
    if (result.menu.animationMs < 0)
        return fail(QStringLiteral("config %1: menu.animationMs must be >= 0").arg(path));

    const QJsonArray sectorArr = root.value(QLatin1String("sectors")).toArray();
    if (sectorArr.isEmpty())
        return fail(QStringLiteral("config %1: sectors array must not be empty").arg(path));

    for (int i = 0; i < sectorArr.size(); ++i) {
        const QJsonObject so = sectorArr.at(i).toObject();
        if (so.isEmpty())
            return fail(badField(path, i, "object"));

        SectorSpec spec;
        const QString type = so.value(QLatin1String("type")).toString();
        if (!typeFromString(type, &spec.type))
            return fail(badField(path, i, "type")
                        + QStringLiteral(" (unknown '%1')").arg(type));

        spec.displayName = so.value(QLatin1String("displayName")).toString().trimmed();
        if (spec.displayName.isEmpty())
            return fail(badField(path, i, "displayName"));

        // P5（docs/14）：可选 color / icon；fail-fast 与整体校验策略一致
        spec.color = so.value(QLatin1String("color")).toString().trimmed();
        if (!spec.color.isEmpty()
            && !QColor::isValidColor(spec.color))
            return fail(badField(path, i, "color")
                        + QStringLiteral(" (invalid '%1')").arg(spec.color));
        spec.icon = so.value(QLatin1String("icon")).toString().trimmed();
        if (!spec.icon.isEmpty() && !QFile::exists(spec.icon))
            return fail(badField(path, i, "icon")
                        + QStringLiteral(" (qrc resource not found: %1)")
                              .arg(spec.icon));

        if (spec.type == SectorSpec::Type::Launch) {
            spec.targetType = so.value(QLatin1String("targetType")).toString();
            if (!isLaunchTargetType(spec.targetType))
                return fail(badField(path, i, "targetType")
                            + QStringLiteral(" (unknown '%1')").arg(spec.targetType));
            spec.target = so.value(QLatin1String("target")).toString().trimmed();
            if (spec.target.isEmpty())
                return fail(badField(path, i, "target"));
            // url 是网络地址非文件系统路径，跳过存在性检查（docs/13 §2）
            if (spec.targetType != QLatin1String("url")
                && !QFileInfo::exists(spec.target))
                return fail(badField(path, i, "target")
                            + QStringLiteral(" (not found: %1)").arg(spec.target));
            const QJsonArray argArr = so.value(QLatin1String("args")).toArray();
            for (const QJsonValue &v : argArr)
                spec.args << v.toString();
        }

        if (spec.type == SectorSpec::Type::Shortcut) {
            spec.keys = so.value(QLatin1String("keys")).toString().trimmed();
            if (spec.keys.isEmpty())
                return fail(badField(path, i, "keys"));
            // docs/12 Q2：加载时语法校验（Mod+Key 唯一语法源），非法 exit 2
            quint32 mods = 0;
            quint32 vk = 0;
            QString parseError;
            if (!Pk::parseCombo(spec.keys, &mods, &vk, &parseError))
                return fail(badField(path, i, "keys")
                            + QStringLiteral(" (%1)").arg(parseError));
            spec.targetAppId = so.value(QLatin1String("targetAppId")).toString();
        }

        if (spec.type == SectorSpec::Type::Media) {
            spec.targetAppId = so.value(QLatin1String("targetAppId")).toString().trimmed();
            if (spec.targetAppId.isEmpty())
                return fail(badField(path, i, "targetAppId"));
            // docs/11 Q2：action 白名单，未知值配置即报错（提前拦截）
            spec.mediaAction =
                so.value(QLatin1String("action")).toString().trimmed().toLower();
            if (spec.mediaAction.isEmpty())
                return fail(badField(path, i, "action"));
            static const char *kMediaActions[] = {
                "playpause", "play", "pause", "next", "previous"
            };
            bool knownAction = false;
            for (const char *a : kMediaActions) {
                if (spec.mediaAction == QLatin1String(a)) {
                    knownAction = true;
                    break;
                }
            }
            if (!knownAction)
                return fail(badField(path, i, "action")
                            + QStringLiteral(" (unknown '%1', valid: "
                                             "playPause/play/pause/next/previous)")
                                .arg(spec.mediaAction));
        }

        result.sectors.append(spec);
    }

    *out = result;
    return true;
}

bool AppConfig::writeDefault(const QString &path, QString *error)
{
    // 默认配置必须能通过 load() 自身的校验：
    // 记事本路径与用户目录在所有 Windows 上都存在
    QJsonObject menu;
    menu.insert(QLatin1String("radius"), 180);
    menu.insert(QLatin1String("innerRadius"), 60);
    menu.insert(QLatin1String("animationMs"), 200);

    QJsonArray sectors;

    QJsonObject sw;
    sw.insert(QLatin1String("type"), QLatin1String("switchWindow"));
    sw.insert(QLatin1String("displayName"), QStringLiteral("切换窗口"));
    sw.insert(QLatin1String("icon"), QLatin1String(":/switch.png"));
    sectors.append(sw);

    QJsonObject exe;
    exe.insert(QLatin1String("type"), QLatin1String("launch"));
    exe.insert(QLatin1String("displayName"), QStringLiteral("记事本"));
    exe.insert(QLatin1String("targetType"), QLatin1String("exe"));
    exe.insert(QLatin1String("target"), QStringLiteral("C:/Windows/System32/notepad.exe"));
    exe.insert(QLatin1String("args"), QJsonArray());
    sectors.append(exe);

    QJsonObject folder;
    folder.insert(QLatin1String("type"), QLatin1String("launch"));
    folder.insert(QLatin1String("displayName"), QStringLiteral("用户目录"));
    folder.insert(QLatin1String("targetType"), QLatin1String("folder"));
    folder.insert(QLatin1String("target"), QDir::homePath());
    sectors.append(folder);

    QJsonObject url;
    url.insert(QLatin1String("type"), QLatin1String("launch"));
    url.insert(QLatin1String("displayName"), QStringLiteral("GitHub"));
    url.insert(QLatin1String("targetType"), QLatin1String("url"));
    url.insert(QLatin1String("target"), QLatin1String("https://github.com"));
    url.insert(QLatin1String("icon"), QLatin1String(":/launch.png"));
    sectors.append(url);

    QJsonObject sc;
    sc.insert(QLatin1String("type"), QLatin1String("shortcut"));
    sc.insert(QLatin1String("displayName"), QStringLiteral("复制"));
    sc.insert(QLatin1String("keys"), QLatin1String("Ctrl+C"));
    sc.insert(QLatin1String("color"), QLatin1String("#2E7D32"));   // 示范自定义色
    sc.insert(QLatin1String("icon"), QLatin1String(":/shortcut.png"));
    sectors.append(sc);

    QJsonObject media;
    media.insert(QLatin1String("type"), QLatin1String("media"));
    media.insert(QLatin1String("displayName"), QStringLiteral("媒体控制"));
    media.insert(QLatin1String("icon"), QLatin1String(":/media.png"));
    media.insert(QLatin1String("targetAppId"), QLatin1String("Spotify.exe"));
    media.insert(QLatin1String("action"), QLatin1String("playPause"));
    sectors.append(media);

    QJsonObject root;
    root.insert(QLatin1String("hotkey"), QLatin1String("Alt+Space"));
    root.insert(QLatin1String("menu"), menu);
    root.insert(QLatin1String("sectors"), sectors);

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = QStringLiteral("config: cannot write %1").arg(path);
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}
