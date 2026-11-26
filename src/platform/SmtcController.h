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
//
// P4 曲目监视（docs/14）：watchSession 订阅 SessionsChanged /
// MediaPropertiesChanged / PlaybackInfoChanged，变更经工作线程汇总后
// invokeMethod 回主线程发 trackInfoChanged；title 为空 = 无活跃会话
// （宿主回退 displayName）。事件回调在 WinRT 线程池线程触发，
// 只做入队（weak_ptr 防析构悬垂），所有 WinRT 调用仍串行在工作线程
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

    // P4：监视绑定应用的 SMTC 会话（幂等，重复调用只更新目标）→
    // 会话出现/消失、曲目变更、播放/暂停时发 trackInfoChanged（主线程）
    void watchSession(const QString &appId);

signals:
    void scanFinished(const QList<Pk::SmtcSessionInfo> &sessions);

    // verifyStatus：命令发出后 2s 内捕获到 PlaybackInfoChanged 时的新状态；
    // 空 = 窗口期内未捕获事件（如 next/previous 可能不触发该事件）
    void commandFinished(const QString &appId, Pk::MediaCommand cmd,
                         bool ok, const QString &error,
                         const QString &verifyStatus);

    // P4：title 为空 = 绑定应用无活跃会话（宿主回退 displayName）
    void trackInfoChanged(const QString &appId, const QString &title,
                          const QString &artist, bool playing);

private:
    void refreshTrack();   // 工作线程：重读绑定会话状态（docs/14 P4）

    struct Impl;
    // shared_ptr：WinRT 事件回调捕获 weak_ptr<Impl>，控制器析构后
    // 回调 lock() 失败即变 no-op（防线程池回调悬垂，docs/14 P4）
    std::shared_ptr<Impl> d;

    // P4 去重状态（仅主线程 touch，invokeMethod lambda 内）
    QString lastTrackTitle_;
    QString lastTrackArtist_;
    bool lastTrackPlaying_ = false;
};

} // namespace Pk
