// ============================================================
// registerHotkeyWithFallback 实现
// ============================================================

#include "HotkeyInstaller.h"

#include <QDebug>

QString registerHotkeyWithFallback(HotkeyManager &mgr, quintptr hwnd,
                                   quint32 id, const QString &preferredCombo)
{
    quint32 mods = 0;
    quint32 vk = 0;

    // 1. 首选组合（来自配置）
    QString parseError;
    if (Pk::parseCombo(preferredCombo, &mods, &vk, &parseError)
        && mgr.registerHotkey(hwnd, id, mods, vk))
        return preferredCombo;
    if (!parseError.isEmpty())
        qWarning() << "[hotkey] cannot parse preferred combo:" << preferredCombo
                   << "-" << parseError;

    // 2. 降级链（跳过与首选相同的组合）
    static const char *kFallbacks[] = { "Ctrl+Alt+P", "Ctrl+Shift+P" };
    for (const char *fb : kFallbacks) {
        const QString label = QString::fromLatin1(fb);
        if (label.compare(preferredCombo, Qt::CaseInsensitive) == 0)
            continue;
        if (Pk::parseCombo(label, &mods, &vk, &parseError)
            && mgr.registerHotkey(hwnd, id, mods, vk)) {
            qWarning() << "[hotkey] preferred combo unavailable, using fallback:"
                       << label;
            return label;
        }
    }
    return QString();
}
