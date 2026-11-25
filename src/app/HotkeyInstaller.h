#pragma once

// ============================================================
// registerHotkeyWithFallback — 首选热键 + 降级链注册
// （阶段1切片1确立的结论：Alt+Space 常被 PowerToys Run 等占用，
//  必须有可见反馈与自动降级；阶段1/2 演示与产品共用此逻辑）
// ============================================================

#include <QString>

#include "platform/HotkeyManager.h"

// 在 hwnd 上注册 preferredCombo；解析失败或被占用（gle 1409）时
// 按降级链尝试。返回实际生效的组合键文本；全部失败返回空串。
// 失败原因（gle）由 HotkeyManager 内部以日志输出。
QString registerHotkeyWithFallback(HotkeyManager &mgr, quintptr hwnd,
                                   quint32 id, const QString &preferredCombo);
