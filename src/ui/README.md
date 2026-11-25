# src/ui/ — 纯 UI 控件层

环形菜单 PieMenu 浮层（阶段 1）：绘制、扇区命中、键盘导航、展开动画。

约束（工程化分层的关键）：
- 不 include 任何 Windows 头文件，不调用任何系统 API
- 只通过信号把"用户意图"发出去（如 `sectorActivated(int index)`），
  由上层决定这个扇区干什么 —— UI 与行为解耦，才能被单元测试
- 所有坐标使用浮点（qreal），按 `devicePixelRatio` 换算，
  避免高 DPI 下扇区之间出现 1px 缝隙（agents.md §7.1）
