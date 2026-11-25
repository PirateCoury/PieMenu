#pragma once

// ============================================================
// Phase0Slices — agents.md 第 9 节"第 0 阶段"的五个技术验证切片
// （禁止写 UI；仅验证系统 API 在 Qt 环境下成立）
//
// 运行方式：PieMenu.exe --slice=N
//   1 = 全局热键 RegisterHotKey + 前台窗口记录
//   2 = Per-Monitor-V2 DPI 多显示器坐标一致性
//   3 = 无边框浮窗获得/交还键盘焦点
//   4 = 焦点交还 → 延迟 → SendInput 组合键
//   5 = EnumWindows 过滤枚举 + SetForegroundWindow 切换
// ============================================================

#include <QString>

namespace Phase0Slices {
int runSlice1Hotkey();
int runSlice2Dpi();
int runSlice3Focus();
int runSlice4SendInput(const QString &targetSubstr);
int runSlice5Enum(int activateIndex);
} // namespace Phase0Slices
