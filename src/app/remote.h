// 单实例套接字: 已有实例收后来进程 (或灵动岛) 发的一行命令, 有回答的回一行, 订阅的连接收推送;
// 以及桌面歌词开关命令的解析
#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <functional>
#include <optional>

class QLocalServer;
class QLocalSocket;

namespace hxdl {

// lyrics on / lyrics off / lyrics toggle 改浮层, lyrics? 只问; 都回之后的状态
enum class LyricsCommand { On, Off, Toggle, Query };

std::optional<LyricsCommand> parseLyricsCommand(const QByteArray &line);
// 命令执行后浮层该不该显示
bool lyricsShownAfter(LyricsCommand c, bool shown);
QByteArray lyricsReply(bool shown);

class CommandServer : public QObject {
    Q_OBJECT
public:
    // handler 收一行命令 (已去掉首尾空白), 返回的非空字节作为回答加换行写回
    using Handler = std::function<QByteArray(const QByteArray &)>;

    CommandServer(QString name, Handler handler, QObject *parent = nullptr);
    bool listen();
    QString errorString() const;
    // 订阅命令 (如 lyrics watch): 发它的连接不断开, 先收 snapshot() 一行, 之后每次 broadcast 一行
    void setWatch(QByteArray command, std::function<QByteArray()> snapshot);
    void broadcast(const QByteArray &line);
    int watchers() const { return int(watchers_.size()); }

    // 连上 name 的实例发一行; 连不上返回 nullopt, 否则返回它的回答 (replyWaitMs 为 0 时不等回答, 返回空)
    static std::optional<QByteArray> send(const QString &name, const QByteArray &command, int replyWaitMs = 0);

private:
    QString name_;
    Handler handler_;
    QLocalServer *server_;
    QByteArray watchCommand_;
    std::function<QByteArray()> snapshot_;
    QList<QLocalSocket *> watchers_;
};

} // namespace hxdl
