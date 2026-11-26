// ============================================================
// SmtcController 实现 — docs/11 阶段3规格 §3/§4
// winrt 头仅本文件可见（pimpl 隔离）；链接 windowsapp.lib（CMakeLists）
//
// API 名称注记（agents.md §7.5 与实际 WinRT 投影的差异）：
//   * agents.md 写的 session.SourceAppId() 在 WinRT 投影中不存在，
//     真实 API 是 SourceAppUserModelId()。Win32 应用的 AUMID 就是
//     exe 名（如 "chrome.exe"/"Spotify.exe"），D3 固定绑定语义不变
//   * PlaybackInfo 是方法 GetPlaybackInfo()（非属性投影）
//   * PlaybackInfoChanged 事件签名：
//     TypedEventHandler<Session, PlaybackInfoChangedEventArgs>
// ============================================================

#include "SmtcController.h"

#include <QDebug>
#include <QMetaObject>

#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>

using namespace winrt::Windows::Media::Control;

namespace {

QString qs(const winrt::hstring &h)
{
    return QString::fromWCharArray(h.c_str());
}

const char *statusName(GlobalSystemMediaTransportControlsSessionPlaybackStatus s)
{
    using ST = GlobalSystemMediaTransportControlsSessionPlaybackStatus;
    switch (s) {
    case ST::Closed:   return "Closed";
    case ST::Opened:   return "Opened";
    case ST::Changing: return "Changing";
    case ST::Stopped:  return "Stopped";
    case ST::Playing:  return "Playing";
    case ST::Paused:   return "Paused";
    default:           return "Unknown";
    }
}

// 仅工作线程调用：命令生效验证（docs/11 §3.6）——
// 订阅 PlaybackInfoChanged，窗口 2s，随后取消订阅并读回当前状态
QString waitForStatusChange(
    const GlobalSystemMediaTransportControlsSession &session)
{
    std::mutex m;
    std::condition_variable cv;
    bool changed = false;

    const winrt::event_token token = session.PlaybackInfoChanged(
        [&](auto &&, auto &&) {
            std::lock_guard<std::mutex> lk(m);
            changed = true;
            cv.notify_all();
        });

    {
        std::unique_lock<std::mutex> lk(m);
        cv.wait_for(lk, std::chrono::seconds(2), [&] { return changed; });
    }
    session.PlaybackInfoChanged(token);   // 取消订阅

    try {
        return QString::fromLatin1(
            statusName(session.GetPlaybackInfo().PlaybackStatus()));
    } catch (...) {
        return {};
    }
}

} // namespace

namespace Pk {

struct SmtcController::Impl
{
    // ---- 主线程访问 ----
    std::thread worker;
    std::mutex mtx;
    std::condition_variable cv;
    std::deque<std::function<void()>> tasks;
    bool quitting = false;

    // ---- P4 曲目监视（mtx 保护；WinRT 对象仅工作线程触碰）----
    QString watchAppId;                 // 正在监视的绑定应用
    bool watchRequested = false;
    winrt::event_token mgrToken{};      // manager.SessionsChanged
    bool mgrSubscribed = false;
    GlobalSystemMediaTransportControlsSession watchedSession{nullptr};
    winrt::event_token propToken{};     // session.MediaPropertiesChanged
    winrt::event_token playToken{};     // session.PlaybackInfoChanged
    bool sessionSubscribed = false;

    // ---- 仅工作线程访问 ----
    GlobalSystemMediaTransportControlsSessionManager manager{nullptr};
    bool managerReady = false;

    void startWorker(SmtcController *q)
    {
        worker = std::thread([this, q] {
            bool apartmentOk = false;
            try {
                winrt::init_apartment(winrt::apartment_type::multi_threaded);
                apartmentOk = true;
            } catch (const winrt::hresult_error &e) {
                qWarning() << "[smtc] init_apartment failed:" << qs(e.message());
            } catch (...) {
                qWarning() << "[smtc] init_apartment failed (unknown error)";
            }

            for (;;) {
                std::function<void()> task;
                {
                    std::unique_lock<std::mutex> lk(mtx);
                    cv.wait(lk, [this] { return quitting || !tasks.empty(); });
                    if (quitting && tasks.empty())
                        break;
                    task = std::move(tasks.front());
                    tasks.pop_front();
                }
                task();
            }

            if (apartmentOk)
                winrt::uninit_apartment();
        });
    }

    void post(SmtcController *q, std::function<void()> f)
    {
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (!worker.joinable())   // 懒启动：首次使用才建线程（docs/11 §3.3）
                startWorker(q);
            tasks.push_back(std::move(f));
        }
        cv.notify_all();
    }

    // P4：重新订阅绑定会话级事件（每次 refresh 都重订——会话对象可能
    // 被投影层重新包装，统一重订最稳）。仅工作线程调用
    void subscribeSession(SmtcController *q, const std::shared_ptr<Impl> &self,
                          const GlobalSystemMediaTransportControlsSession &s)
    {
        std::weak_ptr<Impl> wp = self;
        // 事件回调在 WinRT 线程池触发：只入队一个 refresh 任务；
        // weak_ptr 保证控制器析构后回调变 no-op，不悬垂
        auto onEvent = [wp, q](auto &&, auto &&) {
            if (auto impl = wp.lock())
                impl->post(q, [q] { q->refreshTrack(); });
        };
        if (sessionSubscribed) {
            try { watchedSession.MediaPropertiesChanged(propToken); } catch (...) {}
            try { watchedSession.PlaybackInfoChanged(playToken); } catch (...) {}
        }
        watchedSession = s;
        propToken = s.MediaPropertiesChanged(onEvent);
        playToken = s.PlaybackInfoChanged(onEvent);
        sessionSubscribed = true;
    }

    // 仅工作线程：解除会话级订阅（会话消失时）
    void unsubscribeSession()
    {
        if (!sessionSubscribed)
            return;
        try { watchedSession.MediaPropertiesChanged(propToken); } catch (...) {}
        try { watchedSession.PlaybackInfoChanged(playToken); } catch (...) {}
        watchedSession = nullptr;
        sessionSubscribed = false;
    }

    // 仅工作线程调用：懒初始化 SessionManager + 冷启动重试（docs/11 §3.3）
    bool ensureManager(QString *error)
    {
        if (managerReady)
            return true;
        for (int attempt = 1; attempt <= 5; ++attempt) {
            try {
                manager = GlobalSystemMediaTransportControlsSessionManager::
                    RequestAsync().get();
                managerReady = true;
                return true;
            } catch (const winrt::hresult_error &e) {
                qWarning() << "[smtc] RequestAsync attempt" << attempt
                           << "failed:" << qs(e.message());
            } catch (...) {
                qWarning() << "[smtc] RequestAsync attempt" << attempt
                           << "failed (unknown error)";
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(400));
        }
        if (error)
            *error = QStringLiteral("service-not-ready");
        return false;
    }
};

SmtcController::SmtcController(QObject *parent)
    : QObject(parent), d(std::make_shared<Impl>())
{
}

SmtcController::~SmtcController()
{
    // 先解除事件订阅再停线程：防止析构后线程池回调仍触发任务入队
    {
        std::lock_guard<std::mutex> lk(d->mtx);
        if (d->mgrSubscribed) {
            try { d->manager.SessionsChanged(d->mgrToken); } catch (...) {}
            d->mgrSubscribed = false;
        }
        if (d->sessionSubscribed) {
            try { d->watchedSession.MediaPropertiesChanged(d->propToken); } catch (...) {}
            try { d->watchedSession.PlaybackInfoChanged(d->playToken); } catch (...) {}
            d->sessionSubscribed = false;
        }
        d->quitting = true;
    }
    d->cv.notify_all();
    if (d->worker.joinable())
        d->worker.join();
}

void SmtcController::scan()
{
    d->post(this, [this] {
        QString err;
        QList<SmtcSessionInfo> out;

        if (!d->ensureManager(&err)) {
            qWarning() << "[smtc] scan unavailable:" << err;
        } else {
            try {
                auto sessions = d->manager.GetSessions();
                for (const auto &s : sessions) {
                    SmtcSessionInfo info;
                    info.appId = qs(s.SourceAppUserModelId());
                    try {
                        info.playbackStatus = QString::fromLatin1(
                            statusName(s.GetPlaybackInfo().PlaybackStatus()));
                    } catch (...) {
                    }
                    try {
                        const auto props = s.TryGetMediaPropertiesAsync().get();
                        info.title = qs(props.Title());
                        info.artist = qs(props.Artist());
                    } catch (...) {
                    }
                    out.append(info);
                }
            } catch (const winrt::hresult_error &e) {
                qWarning() << "[smtc] scan failed:" << qs(e.message());
            } catch (...) {
                qWarning() << "[smtc] scan failed (unknown error)";
            }
        }

        QMetaObject::invokeMethod(
            this, [this, out] { emit scanFinished(out); },
            Qt::QueuedConnection);
    });
}

void SmtcController::sendCommand(const QString &appId, MediaCommand cmd)
{
    d->post(this, [this, appId, cmd] {
        QString error;
        QString verify;
        bool ok = false;

        QString mgrError;
        if (!d->ensureManager(&mgrError)) {
            error = mgrError;   // "service-not-ready"
        } else {
            // D3 固定绑定：AUMID 大小写不敏感，取第一个命中（docs/11 §3.4）
            // Win32 应用 AUMID = exe 名；UWP 应用 = 包名
            GlobalSystemMediaTransportControlsSession session{nullptr};
            try {
                auto sessions = d->manager.GetSessions();
                for (const auto &s : sessions) {
                    if (QString::compare(qs(s.SourceAppUserModelId()), appId,
                                         Qt::CaseInsensitive) == 0) {
                        session = s;
                        break;
                    }
                }
            } catch (const winrt::hresult_error &e) {
                qWarning() << "[smtc] GetSessions failed:" << qs(e.message());
            } catch (...) {
                qWarning() << "[smtc] GetSessions failed (unknown error)";
            }

            if (!session) {
                error = QStringLiteral("no-active-session");
            } else {
                using ST = GlobalSystemMediaTransportControlsSessionPlaybackStatus;
                try {
                    bool issued = false;
                    switch (cmd) {
                    case MediaCommand::Play:
                        issued = session.TryPlayAsync().get();
                        break;
                    case MediaCommand::Pause:
                        issued = session.TryPauseAsync().get();
                        break;
                    case MediaCommand::Next:
                        issued = session.TrySkipNextAsync().get();
                        break;
                    case MediaCommand::Previous:
                        issued = session.TrySkipPreviousAsync().get();
                        break;
                    case MediaCommand::PlayPause: {
                        // docs/11 §3.5：Playing → 暂停，其余 → 播放
                        const ST st = session.GetPlaybackInfo().PlaybackStatus();
                        issued = (st == ST::Playing)
                                     ? session.TryPauseAsync().get()
                                     : session.TryPlayAsync().get();
                        break;
                    }
                    }
                    if (!issued)
                        error = QStringLiteral("command-rejected");
                    else
                        ok = true;
                } catch (const winrt::hresult_error &e) {
                    qWarning() << "[smtc] command failed:" << qs(e.message());
                    error = QStringLiteral("command-failed");
                } catch (...) {
                    qWarning() << "[smtc] command failed (unknown error)";
                    error = QStringLiteral("command-failed");
                }

                if (ok)
                    verify = waitForStatusChange(session);
            }
        }

        QMetaObject::invokeMethod(
            this,
            [this, appId, cmd, ok, error, verify] {
                emit commandFinished(appId, cmd, ok, error, verify);
            },
            Qt::QueuedConnection);
    });
}

void SmtcController::watchSession(const QString &appId)
{
    if (appId.isEmpty())
        return;
    d->post(this, [this, appId] {
        if (!d->ensureManager(nullptr)) {
            qWarning() << "[smtc] watch unavailable (service-not-ready)";
            return;   // 宿主侧扇区保持 displayName 回退显示
        }

        {
            std::lock_guard<std::mutex> lk(d->mtx);
            d->watchAppId = appId;
            d->watchRequested = true;
            if (!d->mgrSubscribed) {
                // 一次性订阅会话列表变化（增/删）；内容变化走会话级事件
                std::weak_ptr<Impl> wp = d;
                SmtcController *ctrl = this;
                auto onSessionsChanged = [wp, ctrl](auto &&, auto &&) {
                    if (auto impl = wp.lock())
                        impl->post(ctrl, [ctrl] { ctrl->refreshTrack(); });
                };
                d->mgrToken = d->manager.SessionsChanged(onSessionsChanged);
                d->mgrSubscribed = true;
            }
        }
        refreshTrack();   // 首次读当前状态
    });
}

void SmtcController::refreshTrack()
{
    // 工作线程。读取绑定会话的曲目/艺术家/状态，回主线程发信号
    QString appId;
    {
        std::lock_guard<std::mutex> lk(d->mtx);
        appId = d->watchAppId;
    }
    if (appId.isEmpty() || !d->ensureManager(nullptr))
        return;

    GlobalSystemMediaTransportControlsSession session{nullptr};
    try {
        auto sessions = d->manager.GetSessions();
        for (const auto &s : sessions) {
            if (QString::compare(qs(s.SourceAppUserModelId()), appId,
                                 Qt::CaseInsensitive) == 0) {
                session = s;
                break;
            }
        }
    } catch (const winrt::hresult_error &e) {
        qWarning() << "[smtc] watch GetSessions failed:" << qs(e.message());
        return;
    } catch (...) {
        qWarning() << "[smtc] watch GetSessions failed (unknown error)";
        return;
    }

    QString title;
    QString artist;
    bool playing = false;

    if (!session) {
        d->unsubscribeSession();   // 会话消失 → 清空回退
    } else {
        d->subscribeSession(this, d, session);
        try {
            const auto props = session.TryGetMediaPropertiesAsync().get();
            title = qs(props.Title());
            artist = qs(props.Artist());
        } catch (...) {
        }
        try {
            playing = session.GetPlaybackInfo().PlaybackStatus()
                      == GlobalSystemMediaTransportControlsSessionPlaybackStatus
                             ::Playing;
        } catch (...) {
        }
    }

    // 回主线程发射；去重（PlaybackInfoChanged 伴随 Changing 连发，
    // 避免无谓的 update()）
    QMetaObject::invokeMethod(
        this,
        [this, appId, title, artist, playing] {
            if (title == lastTrackTitle_ && artist == lastTrackArtist_
                && playing == lastTrackPlaying_)
                return;
            lastTrackTitle_ = title;
            lastTrackArtist_ = artist;
            lastTrackPlaying_ = playing;
            emit trackInfoChanged(appId, title, artist, playing);
        },
        Qt::QueuedConnection);
}

} // namespace Pk
