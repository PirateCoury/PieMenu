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
    : QObject(parent), d(std::make_unique<Impl>())
{
}

SmtcController::~SmtcController()
{
    {
        std::lock_guard<std::mutex> lk(d->mtx);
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

} // namespace Pk
