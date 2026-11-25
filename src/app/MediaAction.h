#pragma once

// ============================================================
// MediaAction — media 扇区动作编排（阶段 3，docs/11-阶段3规格.md）
// config 的 action 字符串 → MediaCommand 映射 + 异步发送；
// 结果反馈由宿主监听 SmtcController::commandFinished 完成
// （ok → 关闭菜单；失败 → hub 提示，MUST NOT 静默，§7.5）
// ============================================================

#include "config/AppConfig.h"
#include "platform/SmtcController.h"

namespace MediaActions {

// 返回 false = config action 值非法（AppConfig 白名单应已拦截，此处防御）
bool executeMedia(const SectorSpec &spec, Pk::SmtcController &controller);

// --smtc-scan 诊断工具：枚举 SMTC 会话打印 SourceAppId/状态/曲名后退出
// （SourceAppId 取值靠现场发现，docs/11 §3.4）
int runScanTool();

} // namespace MediaActions
