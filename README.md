# PieMenu — Windows 饼状效率菜单

macOS 风格环形/饼状菜单的 Windows 复刻：全局热键唤出，鼠标/键盘快速
切换窗口、启动应用/文件夹/文档、触发快捷键、控制媒体播放。

> 需求与开发约束的唯一来源：[agents.md](agents.md)。
> 开发前必读 agents.md 第 10 节（工作流协议：需求对齐 → 规格 → 单阶段推进）。

## 当前状态

**工程骨架已就绪，功能代码尚未开始**（第 0 阶段之前的准备工作）：

- [x] CMake 工程 + Qt6 Widgets 可编译骨架（`src/main.cpp` 仅验证工具链）
- [x] 一键构建 / 打包脚本（`scripts/build.ps1`、`scripts/package.ps1`）
- [x] Git 规范：提交模板 `.gitmessage` + 分支策略（见 docs/02）
- [x] Qt / STL 学习文档（docs/01 ~ 07：构建指南、Git 规范、内存模型、信号槽底层、组件与第三方库、容器对比、PyQt5 迁移）
- [x] 阶段 0：五项技术验证切片全部通过
  （切片1 热键+前台记录 / 2 DPI坐标 / 3 浮窗焦点 / 4 SendInput / 5 窗口枚举；
  步骤与预期输出见 docs/08）
- [ ] 阶段 1~4：见 agents.md 第 9 节

## 快速开始

环境要求与原理详见 **docs/01**。硬性前置：Windows 10 1607+ x64、
Visual Studio 2022（含"使用 C++ 的桌面开发"工作负载）、
Qt 6.2+ 的 **MSVC 2019/2022 64-bit** 套件、CMake ≥ 3.21、Git。

```powershell
# 本机：QT_ROOT_DIR 已配置（D:\Qt\6.5.3\msvc2019_64），新开终端无需 -QtRoot：
powershell -ExecutionPolicy Bypass -File scripts\build.ps1      # 开发构建（Debug）
powershell -ExecutionPolicy Bypass -File scripts\package.ps1    # 一键打包 → dist\ 便携 zip

# 其他机器：显式传 -QtRoot，或先 setx QT_ROOT_DIR C:\Qt\6.5.3\msvc2019_64
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -QtRoot C:\Qt\6.5.3\msvc2019_64
```

## 文档索引

| 文档 | 内容 |
|---|---|
| [docs/01-项目结构与构建打包指南.md](docs/01-项目结构与构建打包指南.md) | 目录分层设计、CMake 原理、打包每一步为什么存在、环境要求、排错表 |
| [docs/02-Git工作流与提交规范.md](docs/02-Git工作流与提交规范.md) | 提交模板用法、type 规范与正反例、分支策略、阶段 tag |
| [docs/03-Qt内存模型-对象在堆栈还是临时空间.md](docs/03-Qt内存模型-对象在堆栈还是临时空间.md) | **必读**：堆/栈/临时/寄存器、Qt 对象树所有权、智能指针、隐式共享 |
| [docs/04-Qt信号槽与事件循环底层.md](docs/04-Qt信号槽与事件循环底层.md) | moc 原理、连接类型、事件循环、nativeEvent 与本项目热键接入 |
| [docs/05-Qt常用组件与第三方库指南.md](docs/05-Qt常用组件与第三方库指南.md) | 本项目组件图鉴（含内存归属）、第三方库接入方式、静态/动态库 |
| [docs/06-Qt容器与STL对比.md](docs/06-Qt容器与STL对比.md) | QList/QHash/QString vs std、COW、遍历进化、常用算法 |
| [docs/07-从PyQt5到Qt-Cpp迁移指南.md](docs/07-从PyQt5到Qt-Cpp迁移指南.md) | 语法映射大表、线程模型差异、新手十坑、学习路线 |

## 目录结构

见 docs/01 第 1 节（带注释的完整目录树与分层依赖规则）。
