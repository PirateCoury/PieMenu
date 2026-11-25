// ============================================================
// InputInjector 实现 —— windows.h 只允许出现在 .cpp 中
// 组合键语法解析统一复用 Pk::parseCombo（阶段2重构，行为不变）
// ============================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "InputInjector.h"

#include "HotkeyManager.h"

#include <QList>

namespace {

void appendKeyEvent(QList<INPUT> *events, UINT vk, bool keyUp)
{
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = static_cast<WORD>(vk);
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    if (keyUp)
        in.ki.dwFlags |= KEYEVENTF_KEYUP;
    events->append(in);
}

} // namespace

bool InputInjector::sendShortcut(const QString &keys)
{
    // "Ctrl+Alt+T" → 修饰键位集 + 一个主键（语法唯一实现见 Pk::parseCombo）
    quint32 mods = 0;
    quint32 keyVk = 0;
    QString parseError;
    if (!Pk::parseCombo(keys, &mods, &keyVk, &parseError))
        return false;

    QList<UINT> modVks;
    if (mods & Pk::ModControl)
        modVks.append(VK_CONTROL);
    if (mods & Pk::ModAlt)
        modVks.append(VK_MENU);
    if (mods & Pk::ModShift)
        modVks.append(VK_SHIFT);
    if (mods & Pk::ModWin)
        modVks.append(VK_LWIN);

    QList<INPUT> events;
    events.reserve(modVks.size() * 2 + 2);
    for (const UINT vk : modVks)              // 修饰键按下
        appendKeyEvent(&events, vk, false);
    appendKeyEvent(&events, static_cast<UINT>(keyVk), false);   // 主键按下
    appendKeyEvent(&events, static_cast<UINT>(keyVk), true);    // 主键抬起
    for (int i = modVks.size() - 1; i >= 0; --i)                // 逆序抬起
        appendKeyEvent(&events, modVks.at(i), true);

    const UINT sent =
        SendInput(static_cast<UINT>(events.size()), events.data(),
                  static_cast<int>(sizeof(INPUT)));
    return sent == static_cast<UINT>(events.size());
}
