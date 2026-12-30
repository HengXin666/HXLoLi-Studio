// 单实例套接字: 后来的进程 (或灵动岛) 发 lyrics on/off/toggle/lyrics? 开关桌面歌词并拿到之后的状态, 别的命令照旧不回答
#include "app/remote.h"

#include <QCoreApplication>
#include <QTest>
#include <future>

using namespace hxdl;

class TestRemote : public QObject {
    Q_OBJECT

    QString name_;
    bool shown_ = true;
    QByteArrayList seen_;
    CommandServer *server_ = nullptr;

    // 同 App::runCommand 的歌词分支: 只有 lyrics 命令回答
    QByteArray handle(const QByteArray &line) {
        seen_ << line;
        if (const auto c = parseLyricsCommand(line)) {
            shown_ = lyricsShownAfter(*c, shown_);
            return lyricsReply(shown_);
        }
        return {};
    }

    // 客户端在另一个线程阻塞地等回答, 服务端在本线程的事件循环里答, 同两个进程
    std::optional<QByteArray> ask(const QByteArray &command, int waitMs = 1000) {
        auto f = std::async(std::launch::async,
                            [n = name_, command, waitMs] { return CommandServer::send(n, command, waitMs); });
        while (f.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        return f.get();
    }

private slots:
    void init() {
        name_ = QStringLiteral("hxloli-studio-test-%1").arg(QCoreApplication::applicationPid());
        shown_ = true;
        seen_.clear();
        server_ = new CommandServer(name_, [this](const QByteArray &l) { return handle(l); }, this);
        QVERIFY2(server_->listen(), qPrintable(server_->errorString()));
    }
    void cleanup() { delete server_; }

    void parses() {
        QCOMPARE(parseLyricsCommand("lyrics on"), LyricsCommand::On);
        QCOMPARE(parseLyricsCommand("lyrics off"), LyricsCommand::Off);
        QCOMPARE(parseLyricsCommand("lyrics toggle"), LyricsCommand::Toggle);
        QCOMPARE(parseLyricsCommand("lyrics?"), LyricsCommand::Query);
        QVERIFY(!parseLyricsCommand("lyrics"));
        QVERIFY(!parseLyricsCommand("lyrics maybe"));
        QVERIFY(!parseLyricsCommand("toggle"));
    }

    void onOffAreIdempotent() {
        QCOMPARE(ask("lyrics off"), QByteArray("off"));
        QCOMPARE(ask("lyrics off"), QByteArray("off"));
        QCOMPARE(ask("lyrics on"), QByteArray("on"));
        QCOMPARE(ask("lyrics on"), QByteArray("on"));
        QVERIFY(shown_);
    }

    void toggleFlipsAndQueryOnlyReads() {
        QCOMPARE(ask("lyrics?"), QByteArray("on"));
        QCOMPARE(ask("lyrics toggle"), QByteArray("off"));
        QCOMPARE(ask("lyrics?"), QByteArray("off"));
        QCOMPARE(ask("lyrics?"), QByteArray("off"));
        QCOMPARE(ask("lyrics toggle"), QByteArray("on"));
        QVERIFY(shown_);
    }

    // 发命令的一方 (--next 等, 灵动岛) 不等回答时立即返回; 收到的那一行已去掉换行
    void otherCommandsGetNoReply() {
        QCOMPARE(ask("next", 0), QByteArray());
        QCOMPARE(ask("next", 300), QByteArray());
        QTRY_COMPARE(seen_, (QByteArrayList{"next", "next"}));
    }

    void noInstance() { QCOMPARE(CommandServer::send(name_ + QStringLiteral("-none"), "lyrics?", 300), std::nullopt); }
};

QTEST_GUILESS_MAIN(TestRemote)
#include "test_remote.moc"
