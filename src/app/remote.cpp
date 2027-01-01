#include "app/remote.h"

#include <QLocalServer>
#include <QLocalSocket>

namespace hxdl {

std::optional<LyricsCommand> parseLyricsCommand(const QByteArray &line) {
    if (line == "lyrics?")
        return LyricsCommand::Query;
    if (line == "lyrics on")
        return LyricsCommand::On;
    if (line == "lyrics off")
        return LyricsCommand::Off;
    if (line == "lyrics toggle")
        return LyricsCommand::Toggle;
    return std::nullopt;
}

bool lyricsShownAfter(LyricsCommand c, bool shown) {
    switch (c) {
    case LyricsCommand::On: return true;
    case LyricsCommand::Off: return false;
    case LyricsCommand::Toggle: return !shown;
    case LyricsCommand::Query: return shown;
    }
    return shown;
}

QByteArray lyricsReply(bool shown) {
    return shown ? QByteArrayLiteral("on") : QByteArrayLiteral("off");
}

CommandServer::CommandServer(QString name, Handler handler, QObject *parent)
    : QObject(parent), name_(std::move(name)), handler_(std::move(handler)), server_(new QLocalServer(this)) {
    connect(server_, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *c = server_->nextPendingConnection()) {
            connect(c, &QLocalSocket::readyRead, this, [this, c] {
                const QByteArray line = c->readAll().trimmed();
                if (watchers_.contains(c))
                    return; // 订阅方之后发的不算命令
                if (!watchCommand_.isEmpty() && line == watchCommand_) {
                    watchers_.append(c);
                    c->write((snapshot_ ? snapshot_() : QByteArray()) + '\n');
                    return;
                }
                const QByteArray reply = handler_(line);
                if (!reply.isEmpty())
                    c->write(reply + '\n');
                c->disconnectFromServer(); // 先写完再断
            });
            connect(c, &QLocalSocket::disconnected, this, [this, c] {
                watchers_.removeAll(c);
                c->deleteLater();
            });
        }
    });
}

bool CommandServer::listen() {
    QLocalServer::removeServer(name_); // 上次崩溃留下的套接字
    return server_->listen(name_);
}

void CommandServer::setWatch(QByteArray command, std::function<QByteArray()> snapshot) {
    watchCommand_ = std::move(command);
    snapshot_ = std::move(snapshot);
}

void CommandServer::broadcast(const QByteArray &line) {
    for (QLocalSocket *c : std::as_const(watchers_))
        c->write(line + '\n');
}

QString CommandServer::errorString() const {
    return server_->errorString();
}

std::optional<QByteArray> CommandServer::send(const QString &name, const QByteArray &command, int replyWaitMs) {
    QLocalSocket s;
    s.connectToServer(name);
    if (!s.waitForConnected(300))
        return std::nullopt;
    s.write(command + '\n');
    s.waitForBytesWritten(300);
    if (replyWaitMs <= 0)
        return QByteArray();
    QByteArray reply;
    while (!reply.contains('\n') && s.waitForReadyRead(replyWaitMs))
        reply += s.readAll();
    return (reply + s.readAll()).trimmed();
}

} // namespace hxdl
