#pragma once

// ============================================================
// HotkeyHost — 隐藏原生窗口宿主
// 承担 WM_HOTKEY 消息的接收并转发给 HotkeyManager
// （切片1与阶段1演示宿主共用；无需 Q_OBJECT：仅重写虚函数）
// ============================================================

#include <QWidget>

#include "platform/HotkeyManager.h"

class HotkeyHost : public QWidget
{
public:
    explicit HotkeyHost(HotkeyManager *mgr) : mgr_(mgr) {}

protected:
    bool nativeEvent(const QByteArray &eventType, void *message,
                     qintptr *result) override
    {
        if (eventType == QByteArrayLiteral("windows_generic_MSG")
            && mgr_->handleNativeMessage(message))
            return true;
        return QWidget::nativeEvent(eventType, message, result);
    }

private:
    HotkeyManager *mgr_ = nullptr;
};
