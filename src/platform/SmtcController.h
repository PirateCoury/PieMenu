#pragma once

// ============================================================
// SmtcController — SMTC（GlobalSystemMediaTransportControlsSessionManager）
// 的 Qt 封装（阶段 3，agents.md §7.5 / docs/11-阶段3规格.md）
//
// 线程模型（docs/11 §3.2）：
//   * Qt 主线程是 STA（Qt 启动时 OleInitialize，服务拖放）——在 STA 线程对
//     WinRT 异步对象 .get() 会死锁（回调需回同线程派发），即 agents.md §11
//     "RequestAsync().get() 崩溃"风险的根因
//   * 本类持有专用工作线程（MTA），所有 WinRT 调用在工作线程 .get()，
//     结果经 QMetaObject::invokeMethod 队列投递回主线程信号
//   * winrt 头文件只允许出现在 .cpp（pimpl 隔离，防宏污染其他模块）
//
// 错误码约定（commandFinished.error，ASCII 稳定值，宿主负责转用户文案）：
//   no-active-session / service-not-ready / command-rejected / command-failed
// ============================================================

#include <QList>
#include <QObject>
#include <QString>

#include <memory>

namespace Pk {

enum class MediaCommand { Play, Pause, PlayPause, Next, Previous };

struct SmtcSessionInfo {
    QString appId;           // SourceAppUserModelId()，如 "Spotify.exe" / "chrome.exe"
                             // （agents.md 写作 SourceAppId，实际 API 名见 SmtcController.cpp 注记）
    QString playbackStatus;  // "Playing" / "Paused" / ...
    QString title;           // 可为空（媒体属性，诊断用）
    QString artist;          // 可为空
};

class SmtcController : public QObject
{
    Q_OBJECT
public:
    explicit SmtcController(QObject *parent = nullptr);
    ~SmtcController() override;

    SmtcController(const SmtcController &) = delete;
    SmtcController &operator=(const SmtcController &) = delete;

    // 异步枚举全部会话 → scanFinished（主线程发射）
    void scan();

    // 异步按 appId 匹配会话并发命令（D3 固定绑定：大小写不敏感，
    // 取第一个命中）→ commandFinished
    void sendCommand(const QString &appId, MediaCommand cmd);

signals:
    void scanFinished(const QList<Pk::SmtcSessionInfo> &sessions);

    // verifyStatus：命令发出后 2s 内捕获到 PlaybackInfoChanged 时的新状态；
    // 空 = 窗口期内未捕获事件（如 next/previous 可能不触发该事件）
    void commandFinished(const QString &appId, Pk::MediaCommand cmd,
                         bool ok, const QString &error,
                         const QString &verifyStatus);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace Pk
