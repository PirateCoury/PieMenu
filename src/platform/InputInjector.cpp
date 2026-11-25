// ============================================================
// InputInjector 实现 —— windows.h 只允许出现在 .cpp 中
// ============================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "InputInjector.h"

#include <QList>

namespace {

struct KeyName {
    const wchar_t *name;
    UINT vk;
};

const KeyName kNamedKeys[] = {
    {L"enter", VK_RETURN},   {L"return", VK_RETURN},
    {L"esc", VK_ESCAPE},     {L"escape", VK_ESCAPE},
    {L"space", VK_SPACE},    {L"tab", VK_TAB},
    {L"insert", VK_INSERT},  {L"delete", VK_DELETE},
    {L"home", VK_HOME},      {L"end", VK_END},
    {L"pgup", VK_PRIOR},     {L"pgdn", VK_NEXT},
    {L"left", VK_LEFT},      {L"right", VK_RIGHT},
    {L"up", VK_UP},          {L"down", VK_DOWN},
    {L"f1", VK_F1},   {L"f2", VK_F2},   {L"f3", VK_F3},   {L"f4", VK_F4},
    {L"f5", VK_F5},   {L"f6", VK_F6},   {L"f7", VK_F7},   {L"f8", VK_F8},
    {L"f9", VK_F9},   {L"f10", VK_F10}, {L"f11", VK_F11}, {L"f12", VK_F12},
};

UINT mapKey(const QString &token)
{
    const QString t = token.trimmed().toLower();
    if (t.isEmpty())
        return 0;

    // 单个 ASCII 字符：数字/字母直接映射 VK_0..VK_9 / VK_A..VK_Z
    if (t.size() == 1) {
        const char16_t ch = t.at(0).unicode();
        if (ch >= u'0' && ch <= u'9')
            return UINT(u'0' + (ch - u'0'));
        if (ch >= u'a' && ch <= u'z')
            return UINT(u'A' + (ch - u'a'));
        return 0;
    }

    for (const KeyName &kn : kNamedKeys) {
        if (t == QString::fromWCharArray(kn.name))
            return kn.vk;
    }

    // 其他可打印字符：按当前键盘布局换算，取低字节虚拟键
    const ushort vkScan = VkKeyScanW(t.at(0).unicode());
    if (vkScan != 0xFFFF)
        return UINT(vkScan & 0xFF);
    return 0;
}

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
    // "Ctrl+Alt+T" → ["ctrl", "alt", "t"]（去掉空 token）
    const QStringList parts =
        keys.split(u'+', Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return false;

    QList<UINT> mods;
    UINT keyVk = 0;

    for (const QString &p : parts) {
        const QString t = p.trimmed().toLower();
        if (t == u"ctrl" || t == u"control") {
            mods.append(VK_CONTROL);
        } else if (t == u"alt") {
            mods.append(VK_MENU);
        } else if (t == u"shift") {
            mods.append(VK_SHIFT);
        } else if (t == u"win" || t == u"windows" || t == u"meta") {
            mods.append(VK_LWIN);
        } else if (!t.isEmpty()) {
            keyVk = mapKey(t);
            if (keyVk == 0)
                return false;
        }
    }
    if (keyVk == 0 || mods.size() > 8)
        return false;

    QList<INPUT> events;
    events.reserve(mods.size() * 2 + 2);
    for (const UINT vk : mods)          // 修饰键按下
        appendKeyEvent(&events, vk, false);
    appendKeyEvent(&events, keyVk, false);  // 主键按下
    appendKeyEvent(&events, keyVk, true);   // 主键抬起
    for (int i = mods.size() - 1; i >= 0; --i)  // 修饰键逆序抬起
        appendKeyEvent(&events, mods.at(i), true);

    const UINT sent =
        SendInput(static_cast<UINT>(events.size()), events.data(),
                  static_cast<int>(sizeof(INPUT)));
    return sent == static_cast<UINT>(events.size());
}
