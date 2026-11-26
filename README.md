# PieMenu — Windows 饼状效率菜单

macOS 风格环形/饼状菜单的 Windows 复刻：全局热键在鼠标位置唤出，
鼠标指向 / 键盘导航快速切换窗口、启动应用/文件夹/文档/URL、
向目标应用注入快捷键、按应用固定绑定控制媒体播放（SMTC）。

> 需求与开发约束的唯一来源：[agents.md](agents.md)。
> 开发流程遵循 agents.md 第 10 节（需求对齐 → 规格 → 单阶段推进 → 交付报告）。

## 当前状态

**MVP（agents.md §9 阶段 0~4）全部完成并经实际验证；二期（§3.2）收官**：

- [x] 阶段 0：五项技术验证切片
  （热键+前台记录 / Per-Monitor-V2 DPI 坐标 / 浮窗焦点 / SendInput 时序 / 窗口枚举，见 docs/08）
- [x] 阶段 1：环形菜单控件（QPainter 自绘扇区、极角命中判定、键盘导航、
  展开动画、关闭渐隐、多显示器混合 DPI 正确定位）
- [x] 阶段 2：切换应用 + 启动器（exe / 文件夹 / 文档 / .lnk / URL）+ JSON 配置驱动
- [x] 阶段 3：SMTC 媒体控制（按 SourceAppId 固定绑定播放器，冷启动重试，
  无活跃会话给出可见提示）
- [x] 阶段 4：SendInput 快捷操作（记录前台 → 激活 → 延迟 30~80ms → 注入，
  目标窗口可绑定）
- [x] 二期：弹窗预热加速（首次 584ms → 稳态 ~5ms）、托盘常驻、开机自启、
  媒体扇区实时显示曲目/艺术家、扇区自定义配色与图标
- [x] 工程化：一键构建 / 一键打包（Release + windeployqt + app-local CRT
  运行库 → 便携 zip，解压即用）

## 使用

双击 `PieMenu.exe` 常驻托盘。配置文件 `config.json` 与 exe 同目录，
首次运行自动生成（`--config=path` 可指定其他路径）。

- 全局热键唤出/关闭菜单（默认 `Alt+Space`，被占用时自动回退
  `Ctrl+Alt+P`，可在配置中修改）
- 鼠标指向扇区高亮，点击触发；方向键切换、`Esc` 关闭
- 托盘左键在鼠标位置弹出菜单，右键菜单含开机自启开关
- 媒体扇区按 `targetAppId` 匹配 SMTC 会话，播放/暂停/切歌，并显示当前曲目

打包便携版（含 Qt DLL 与 MSVC 运行库，目标机器免安装 Qt）：

```powershell
powershell -ExecutionPolicy Bypass -File scripts\package.ps1 -QtRoot C:\Qt\6.5.3\msvc2019_64
# 产物：dist\PieMenu-<version>-win64.zip
```

## 从源码构建

环境要求与每一步的原理详见 **docs/01**。硬性前置：Windows 10 1607+ x64、
Visual Studio 2022（含"使用 C++ 的桌面开发"工作负载）、
Qt 6.2+ 的 **MSVC 2019/2022 64-bit** 套件、CMake ≥ 3.21、Git。

```powershell
# 开发构建（Debug，保留控制台日志）
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -QtRoot C:\Qt\6.5.3\msvc2019_64

# 或先设环境变量，之后无需传 -QtRoot：
setx QT_ROOT_DIR C:\Qt\6.5.3\msvc2019_64
```

## 文档索引

| 文档 | 内容 |
|---|---|
| [docs/01-项目结构与构建打包指南.md](docs/01-项目结构与构建打包指南.md) | 目录分层设计、CMake 原理、打包每一步为什么存在、环境要求、排错表 |
| [docs/02-Git工作流与提交规范.md](docs/02-Git工作流与提交规范.md) | 提交模板用法、type 规范与正反例、分支策略、阶段 tag |
| [docs/03-Qt内存模型-对象在堆栈还是临时空间.md](docs/03-Qt内存模型-对象在堆栈还是临时空间.md) | 堆/栈/临时/寄存器、Qt 对象树所有权、智能指针、隐式共享 |
| [docs/04-Qt信号槽与事件循环底层.md](docs/04-Qt信号槽与事件循环底层.md) | moc 原理、连接类型、事件循环、nativeEvent 与本项目热键接入 |
| [docs/05-Qt常用组件与第三方库指南.md](docs/05-Qt常用组件与第三方库指南.md) | 本项目组件图鉴（含内存归属）、第三方库接入方式、静态/动态库 |
| [docs/06-Qt容器与STL对比.md](docs/06-Qt容器与STL对比.md) | QList/QHash/QString vs std、COW、遍历进化、常用算法 |
| [docs/07-从PyQt5到Qt-Cpp迁移指南.md](docs/07-从PyQt5到Qt-Cpp迁移指南.md) | 语法映射大表、线程模型差异、新手十坑、学习路线 |

## 目录结构

见 docs/01 第 1 节（带注释的完整目录树与分层依赖规则）。
