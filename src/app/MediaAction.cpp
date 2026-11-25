// ============================================================
// MediaAction 实现 — docs/11 阶段3规格 §4/§5
// ============================================================

#include "MediaAction.h"

#include <QDebug>
#include <QEventLoop>
#include <QObject>
#include <QTimer>

namespace {

bool commandFromString(const QString &s, Pk::MediaCommand *out)
{
    const QString lower = s.trimmed().toLower();
    if (lower == QLatin1String("playpause")) {
        *out = Pk::MediaCommand::PlayPause;
        return true;
    }
    if (lower == QLatin1String("play")) {
        *out = Pk::MediaCommand::Play;
        return true;
    }
    if (lower == QLatin1String("pause")) {
        *out = Pk::MediaCommand::Pause;
        return true;
    }
    if (lower == QLatin1String("next")) {
        *out = Pk::MediaCommand::Next;
        return true;
    }
    if (lower == QLatin1String("previous")) {
        *out = Pk::MediaCommand::Previous;
        return true;
    }
    return false;
}

} // namespace

namespace MediaActions {

bool executeMedia(const SectorSpec &spec, Pk::SmtcController &controller)
{
    Pk::MediaCommand cmd;
    if (!commandFromString(spec.mediaAction, &cmd)) {
        qWarning() << "[media] unknown action" << spec.mediaAction
                   << "(AppConfig whitelist should have caught this)";
        return false;
    }
    qInfo() << "[media] send" << spec.mediaAction << "appId=" << spec.targetAppId;
    controller.sendCommand(spec.targetAppId, cmd);
    return true;
}

int runScanTool()
{
    Pk::SmtcController controller;
    QEventLoop loop;

    QObject::connect(&controller, &Pk::SmtcController::scanFinished, &loop,
                     [&loop](const QList<Pk::SmtcSessionInfo> &sessions) {
                         if (sessions.isEmpty()) {
                             qInfo() << "[smtc] no active media sessions"
                                     << "(or service not ready)";
                             qInfo() << "[smtc] hint: play something in a media"
                                     << "app, then retry";
                         }
                         int i = 1;
                         for (const Pk::SmtcSessionInfo &s : sessions) {
                             qInfo() << "[smtc] session" << i << ": appId="
                                     << s.appId << "status=" << s.playbackStatus
                                     << "title=" << s.title
                                     << "artist=" << s.artist;
                             ++i;
                         }
                         loop.quit();
                     });

    // 防御性超时：SMTC 调用理论上秒回，15s 无响应按失败退出
    QTimer::singleShot(15000, &loop, [&loop] {
        qWarning() << "[smtc] scan timeout after 15s";
        loop.quit();
    });

    controller.scan();
    loop.exec();
    return 0;
}

} // namespace MediaActions
