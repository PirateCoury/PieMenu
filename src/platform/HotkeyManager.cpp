// ============================================================
// HotkeyManager 实现 —— windows.h 只允许出现在 .cpp 中（分层约束）
// ============================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <QDebug>

#include "HotkeyManager.h"

HotkeyManager::HotkeyManager(QObject *parent) : QObject(parent) {}

HotkeyManager::~HotkeyManager()
{
    unregisterAll();
}

bool HotkeyManager::registerHotkey(quintptr hwndValue, quint32 id,
                                   quint32 modifiers, quint32 virtualKey)
{
    const HWND hwnd = reinterpret_cast<HWND>(hwndValue);
    if (!RegisterHotKey(hwnd, static_cast<int>(id),
                        static_cast<UINT>(modifiers), static_cast<UINT>(virtualKey))) {
        // 失败原因很关键：1409 = 组合键已被其它程序全局注册（如 PowerToys Run）
        const DWORD gle = GetLastError();
        qWarning() << "[HotkeyManager] RegisterHotKey failed, gle=" << gle
                   << (gle == ERROR_HOTKEY_ALREADY_REGISTERED
                           ? "(already registered by another app)"
                           : "");
        return false;
    }
    regs_.append(Registration{hwndValue, id});
    return true;
}

void HotkeyManager::unregisterAll()
{
    for (const Registration &r : regs_)
        UnregisterHotKey(reinterpret_cast<HWND>(r.hwndValue), static_cast<int>(r.id));
    regs_.clear();
}

bool HotkeyManager::handleNativeMessage(void *message)
{
    // Qt 的 "windows_generic_MSG" 事件携带的是 MSG 指针
    const MSG *msg = static_cast<const MSG *>(message);
    if (!msg || msg->message != WM_HOTKEY)
        return false;

    const quint32 id = quint32(msg->wParam);
    for (const Registration &r : regs_) {
        if (r.id == id) {
            emit triggered(id);
            return true;
        }
    }
    return false;
}
