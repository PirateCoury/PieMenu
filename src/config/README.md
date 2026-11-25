# src/config/ — 配置模型层

agents.md §12 JSON 配置（hotkey / menu 几何 / sectors 数组）的
结构体定义、加载与保存（QJsonDocument / QJsonObject）。

- 阶段 1 末：定义结构体 + 读取 menu 几何参数（radius / innerRadius / animationMs）
- 阶段 2：完整扇区动作模型（switchWindow / launch / shortcut / media）
- 缺失或损坏时必须回退到内置默认配置并给出可见提示，不得静默失败（agents.md §8）
