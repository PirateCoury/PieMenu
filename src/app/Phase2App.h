#pragma once

// ============================================================
// Phase2App — 正式应用宿主（docs/10 阶段2规格）
// 配置驱动：config.json → 主菜单扇区 → 真实动作
//   launch      → §7.3 执行（exe/folder/file/lnk）
//   switchWindow→ 菜单原地变窗口选择器（Q1 方案 B）
//   shortcut    → 占位日志（阶段4接入）
//   media       → SMTC 媒体控制（阶段3：docs/11）
// 焦点时序沿用阶段0/1已验证模式（agents.md §7.2）
// ============================================================

#include <QString>

namespace Phase2App {

struct Options {
    QString configPath;      // 空 = exe 同目录 config.json
    bool popupNow = false;   // 跳过热键，立即弹出（验证辅助）
    int timeoutMs = 0;       // >0 时超时自动退出（配合 popup-now）
};

int run(const Options &options);

} // namespace Phase2App
