#pragma once

// ============================================================
// SectorActions — 扇区动作执行器（docs/10 阶段2）
// 只处理 launch 类型（§7.3 全表）；switchWindow 由宿主进入选择器，
// shortcut/media 在宿主侧打"阶段3/4接入"占位日志。
// ============================================================

#include "config/AppConfig.h"

#include <QString>

namespace SectorActions {

// 执行 launch 类扇区；成功返回 true，失败时 error 给出用户可见原因
bool executeLaunch(const SectorSpec &spec, QString *error);

} // namespace SectorActions
