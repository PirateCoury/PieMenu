#pragma once

// ============================================================
// HotkeyManager — 全局热键注册（agents.md §7.6）
// 阶段0切片1：验证 RegisterHotKey 在 Qt 应用中触发，
// 且触发瞬间能正确 GetForegroundWindow()。
//
// 分层约束：对外只暴露 Qt 类型（quintptr 代替 HWND），
// windows.h 只出现在 .cpp 中。
// ============================================================

#include <QList>
#include <QObject>
#include <QString>
#include <QtGlobal>

// Windows 常量的平台无关镜像（值与 Win32 MOD_*/VK_* 完全一致），
// 让上层代码不需要 include windows.h 也能传参
namespace Pk {
enum Modifier : quint32 {
    ModAlt     = 0x0001,   // MOD_ALT
    ModControl = 0x0002,   // MOD_CONTROL
    ModShift   = 0x0004,   // MOD_SHIFT
    ModWin     = 0x0008,   // MOD_WIN
};
enum VirtualKey : quint32 {
    VkEscape = 0x1B,       // VK_ESCAPE
    VkReturn = 0x0D,       // VK_RETURN
    VkP      = 0x50,       // VK 'P'
    VkSpace  = 0x20,       // VK_SPACE
};

// 解析 "Ctrl+Alt+P" 形式的组合键（Mod+Key 语法，全项目唯一实现）；
// 恰好一个非修饰键 + 任意修饰键组合。失败返回 false 并填充 error。
bool parseCombo(const QString &text, quint32 *mods, quint32 *virtualKey,
                QString *error);
} // namespace Pk // namespace Pk

class HotkeyManager : public QObject
{
    Q_OBJECT

public:
    explicit HotkeyManager(QObject *parent = nullptr);
    ~HotkeyManager() override;

    // 在目标原生窗口上注册全局热键；hwndValue 传 QWidget::winId()
    bool registerHotkey(quintptr hwndValue, quint32 id,
                        quint32 modifiers, quint32 virtualKey);
    void unregisterAll();

    // 由宿主窗口的 nativeEvent() 转发调用；返回 true 表示消息已被处理
    bool handleNativeMessage(void *message);

signals:
    void triggered(quint32 id);

private:
    struct Registration {
        quintptr hwndValue = 0;   // 原生 HWND，只在 .cpp 中还原为 HWND 使用
        quint32 id = 0;
    };
    QList<Registration> regs_;
};
