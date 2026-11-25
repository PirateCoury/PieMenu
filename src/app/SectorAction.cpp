// ============================================================
// SectorActions 实现 — agents.md §7.3 逐行落地
// ============================================================

#include "SectorAction.h"

#include <QDesktopServices>
#include <QProcess>
#include <QUrl>

namespace SectorActions {

bool executeLaunch(const SectorSpec &spec, QString *error)
{
    const auto fail = [error](const QString &msg) {
        if (error)
            *error = msg;
        return false;
    };

    if (spec.targetType == QLatin1String("exe")) {
        // args 从 JSON 数组透传；.lnk MUST NOT 走 QProcess（§7.3）
        if (QProcess::startDetached(spec.target, spec.args))
            return true;
        return fail(QStringLiteral("startDetached failed: %1").arg(spec.target));
    }

    if (spec.targetType == QLatin1String("url")) {
        // 网络地址直接走 openUrl；无 scheme 时补 https://（docs/13 §2）
        QUrl url(spec.target);
        if (url.scheme().isEmpty())
            url = QUrl(QStringLiteral("https://") + spec.target);
        if (QDesktopServices::openUrl(url))
            return true;
        return fail(QStringLiteral("openUrl failed: %1").arg(url.toString()));
    }

    // folder / file / lnk → QDesktopServices（内部走 ShellExecute，
    // 能正确解析 .lnk 与文件关联）
    const QUrl url = QUrl::fromLocalFile(spec.target);
    if (QDesktopServices::openUrl(url))
        return true;
    return fail(QStringLiteral("openUrl failed: %1").arg(spec.target));
}

} // namespace SectorActions
