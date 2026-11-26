// ============================================================
// Autostart 实现（docs/14 P2 / Q4）
// 值 = 带引号的 exe 全路径（路径含空格安全）；Debug 路径随构建变，
// 正式使用建议 Release 包固定位置后开启（docs/14 Q4 已注明）
// ============================================================

#include "Autostart.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

namespace Autostart {

namespace {

const QLatin1String kRunKey(
    "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run");
const QLatin1String kValueName("PieMenu");

} // namespace

bool isEnabled()
{
    const QSettings run(kRunKey, QSettings::NativeFormat);
    return !run.value(kValueName).toString().isEmpty();
}

bool setEnabled(bool enable, QString *error)
{
    QSettings run(kRunKey, QSettings::NativeFormat);
    if (enable)
        run.setValue(kValueName,
                     // 带引号（路径含空格安全）+ 反斜杠（Windows 惯例，
                     // applicationFilePath 返回正斜杠）
                     QStringLiteral("\"%1\"")
                         .arg(QDir::toNativeSeparators(
                             QCoreApplication::applicationFilePath())));
    else
        run.remove(kValueName);
    run.sync();

    // 写后读回：注册表写失败（权限/组策略）不能静默
    const bool verified = isEnabled();
    if (verified != enable) {
        if (error)
            *error = QStringLiteral("registry verify failed (write/readback mismatch)");
        return false;
    }
    return true;
}

} // namespace Autostart
