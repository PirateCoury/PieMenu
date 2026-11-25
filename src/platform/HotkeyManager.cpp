// ============================================================
// HotkeyManager 实现 —— windows.h 只允许出现在 .cpp 中（分层约束）
// ============================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <QDebug>
#include <QStringList>

#include "HotkeyManager.h"

namespace {

// 组合键的具名键映射（与 InputInjector 历史表一致）
struct HotKeyName {
    const wchar_t *name;
    quint32 vk;
};

const HotKeyName kHotKeyNames[] = {
    {L"enter", 0x0D},  {L"return", 0x0D},
    {L"esc", 0x1B},    {L"escape", 0x1B},
    {L"space", 0x20},  {L"tab", 0x09},
    {L"insert", 0x2D}, {L"delete", 0x2E},
    {L"home", 0x24},   {L"end", 0x23},
    {L"pgup", 0x21},   {L"pgdn", 0x22},
    {L"left", 0x25},   {L"right", 0x27},
    {L"up", 0x26},     {L"down", 0x28},
    {L"f1", 0x70},  {L"f2", 0x71},  {L"f3", 0x72},  {L"f4", 0x73},
    {L"f5", 0x74},  {L"f6", 0x75},  {L"f7", 0x76},  {L"f8", 0x77},
    {L"f9", 0x78},  {L"f10", 0x79}, {L"f11", 0x7A}, {L"f12", 0x7B},
};

} // namespace

bool Pk::parseCombo(const QString &text, quint32 *mods, quint32 *virtualKey,
                    QString *error)
{
    const auto fail = [error](const char *msg) {
        if (error)
            *error = QString::fromLatin1(msg);
        return false;
    };

    const QStringList parts = text.split(u'+', Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return fail("empty combo string");

    quint32 modsValue = 0;
    quint32 vk = 0;
    int keyCount = 0;

    for (const QString &p : parts) {
        const QString t = p.trimmed().toLower();
        if (t.isEmpty())
            continue;
        if (t == u"ctrl" || t == u"control") {
            modsValue |= ModControl;
            continue;
        }
        if (t == u"alt") {
            modsValue |= ModAlt;
            continue;
        }
        if (t == u"shift") {
            modsValue |= ModShift;
            continue;
        }
        if (t == u"win" || t == u"windows" || t == u"meta") {
            modsValue |= ModWin;
            continue;
        }

        // 非修饰键：恰好一个
        if (++keyCount > 1)
            return fail("only one non-modifier key allowed");

        if (t.size() == 1) {
            const char16_t ch = t.at(0).unicode();
            if (ch >= u'0' && ch <= u'9')
                vk = quint32(u'0' + (ch - u'0'));
            else if (ch >= u'a' && ch <= u'z')
                vk = quint32(u'A' + (ch - u'a'));
            else
                return fail("unsupported single char key");
        } else {
            bool found = false;
            for (const HotKeyName &kn : kHotKeyNames) {
                if (t == QString::fromWCharArray(kn.name)) {
                    vk = kn.vk;
                    found = true;
                    break;
                }
            }
            if (!found) {
                // 其它字符按当前键盘布局换算（取低字节虚拟键）
                const ushort vkScan = VkKeyScanW(t.at(0).unicode());
                if (vkScan == 0xFFFF)
                    return fail("unknown key token");
                vk = quint32(vkScan & 0xFF);
            }
        }
    }

    if (keyCount != 1)
        return fail("exactly one non-modifier key required");
    if (mods)
        *mods = modsValue;
    if (virtualKey)
        *virtualKey = vk;
    return true;
}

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
