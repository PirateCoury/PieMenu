#pragma once

// ============================================================
// Autostart — 开机自启开关（docs/14 P2）
// HKCU\...\Run 键，QSettings NativeFormat 读写；写后读回校验，
// 失败显式报错（MUST NOT 静默，agents.md §8）
// ============================================================

#include <QString>

namespace Autostart {

bool isEnabled();

// 写/删 Run 键并读回验证；失败时 *error 给出原因
bool setEnabled(bool enable, QString *error = nullptr);

} // namespace Autostart
