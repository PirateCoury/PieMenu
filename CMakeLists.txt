cmake_minimum_required(VERSION 3.21)

# ================================================================
# PieMenu — Windows 饼状效率菜单（macOS 风格环形菜单）
# 需求唯一来源：agents.md；构建/打包指南见 docs/01
# ================================================================
project(PieMenu
    VERSION 0.1.0
    DESCRIPTION "Windows pie-style efficiency menu (Qt Widgets)"
    LANGUAGES CXX
)

# ---- 语言标准与 Qt 代码生成 ------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt 的 moc/rcc/uic 自动挂接：头文件里的 Q_OBJECT、后续的 .qrc 资源会被自动编译进目标
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# 统一可执行文件输出目录，方便脚本与 windeployqt 定位（见 scripts/package.ps1）
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

option(PIEMENU_BUILD_TESTS "Build unit tests (QtTest)" OFF)

# ---- 版本号注入：appconfig.h 由 configure_file 生成到 build 目录 --------------
# 版本只在这一处维护（单一事实来源），源码通过 #include "appconfig.h" 使用
configure_file(cmake/appconfig.h.in ${CMAKE_CURRENT_BINARY_DIR}/appconfig.h @ONLY)

# ---- Qt --------------------------------------------------------
# CMake 通过 CMAKE_PREFIX_PATH 找到 Qt 套件，例如：
#   -DCMAKE_PREFIX_PATH=C:/Qt/6.5.3/msvc2019_64
# scripts/build.ps1 会自动传入该参数，无需手动设置
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)

# ---- 主程序 ----------------------------------------------------
# 头文件也列进源码列表：AUTOMOC 依赖它发现 Q_OBJECT 并生成 moc 代码
qt_add_executable(PieMenu
    src/main.cpp
    src/config/AppConfig.h
    src/config/AppConfig.cpp
    src/app/HotkeyHost.h
    src/app/HotkeyInstaller.h
    src/app/HotkeyInstaller.cpp
    src/app/Phase0Slices.h
    src/app/Phase0Slices.cpp
    src/app/Phase1Demo.h
    src/app/Phase1Demo.cpp
    src/app/Phase2App.h
    src/app/Phase2App.cpp
    src/app/MediaAction.h
    src/app/MediaAction.cpp
    src/app/SectorAction.h
    src/app/SectorAction.cpp
    src/platform/DpiHelper.h
    src/platform/DpiHelper.cpp
    src/platform/ForegroundTracker.h
    src/platform/ForegroundTracker.cpp
    src/platform/HotkeyManager.h
    src/platform/HotkeyManager.cpp
    src/platform/InputInjector.h
    src/platform/InputInjector.cpp
    src/platform/WindowEnumerator.h
    src/platform/WindowEnumerator.cpp
    src/platform/Autostart.h
    src/platform/Autostart.cpp
    src/platform/SmtcController.h
    src/platform/SmtcController.cpp
    src/ui/PieMenu.h
    src/ui/PieMenu.cpp
)

# 托盘/扇区图标等资源（AUTORCC 自动编译；图标 MUST 编译进 qrc，
# agents.md §7.6）
qt_add_resources(PieMenu "piemenu_res"
    PREFIX "/"
    BASE res
    FILES res/tray.png
          res/switch.png
          res/launch.png
          res/shortcut.png
          res/media.png
)

# windowsapp.lib：WinRT 激活工厂伞库（阶段3 SMTC，docs/11）
target_link_libraries(PieMenu PRIVATE Qt6::Widgets user32 shcore windowsapp)
target_include_directories(PieMenu PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(MSVC)
    # /utf-8       源码/执行字符集 = UTF-8（代码含中文注释必需，否则报 C4819）
    # /W4          高告警等级
    # /permissive- 严格标准一致性
    target_compile_options(PieMenu PRIVATE /utf-8 /W4 /permissive-)
else()
    target_compile_options(PieMenu PRIVATE -Wall -Wextra)
endif()

# 控制台子系统按构建配置区分：Debug 保留控制台（qDebug 日志可见，
# 開发期必需）；Release 用 Windows 子系统（无黑框，托盘常驻应用
# 不适合带控制台）。$<CONFIG:Release> 是生成器表达式，VS 多配置
# 生成器下按当前构建配置自动取 0/1，打包时无需手动开关。
set_target_properties(PieMenu PROPERTIES WIN32_EXECUTABLE $<CONFIG:Release>)

# ---- 安装占位 --------------------------------------------------
# 发布采用绿色便携包（windeployqt 收集依赖），见 scripts/package.ps1；
# 这里仅保留最小 install 规则，未来可扩展 CPack + NSIS 安装器。
install(TARGETS PieMenu RUNTIME DESTINATION .)

# ---- 测试 ------------------------------------------------------
if(PIEMENU_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
