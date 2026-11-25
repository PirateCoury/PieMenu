# resources/ — 编译期资源

存放 `.qrc` 资源清单与图标/图片。

- 阶段 2（托盘图标）：图标 **必须** 编译进 `.qrc`（agents.md §7.6），
  避免开机自启动时因磁盘路径时序问题加载失败。
- 这里只放原始资源文件（svg/png/qrc），构建产物不要放进来。
- `.qrc` 会被 CMake 的 `CMAKE_AUTORCC` 自动处理，无需手动调用 rcc。
