#pragma once

// ============================================================
// Phase1Demo — 阶段1演示宿主（docs/09-阶段1规格.md）
// 职责：热键注册(降级链) → 记录前台 → 物理定位 → PieMenu::popupAt
//       → sectorActivated 只打日志（MUST NOT 接系统功能）
//       → menuClosed → 恢复原前台焦点
// ============================================================

#include <QString>

namespace Phase1Demo {

struct Options {
    int sectors = 8;
    qreal radius = 180;
    qreal innerRadius = 60;
    int animationMs = 200;
    bool popupNow = false;   // 跳过热键，立即在鼠标处弹出（用于自动化验证）
    int timeoutMs = 0;       // >0 时超时自动退出（popup-now 模式用）
};

int run(const Options &options);

} // namespace Phase1Demo
