// MPRIS2 服务: 把本机播放器挂到会话总线, 媒体键, Plasma 媒体小部件与锁屏都经它控制播放
#pragma once

#include <QDBusObjectPath>
#include <QElapsedTimer>
#include <QObject>
#include <QVariantMap>
#include <functional>

namespace hxdl {

class Library;
class Player;
struct LibraryTrack;

class Mpris : public QObject {
    Q_OBJECT
public:
    struct Hooks {
        std::function<void()> raise;
        std::function<void()> quit;
        std::function<bool()> lyricsShown; // 桌面歌词浮层是否显示, 写进 Metadata 的 hxloli:lyricsShown
    };

    Mpris(Player *player, Library *lib, Hooks hooks, QObject *parent = nullptr);
    ~Mpris() override;

    // 总线上实际注册的名字, 没连上会话总线时为空
    QString serviceName() const { return service_; }

    void raise();
    void quit();
    void playPause();
    void play();
    void pause();
    void stop();
    void next();
    void previous();
    void seekBy(qint64 offsetUs);
    void setPosition(const QDBusObjectPath &track, qint64 positionUs);

    QString playbackStatus() const;
    QVariantMap metadata() const;
    qint64 positionUs() const;
    double volume() const;
    void setVolume(double v);
    bool canGoNext() const;
    bool canPlay() const;
    bool canPause() const;
    bool canSeek() const;
    // 有属性可能变了 (如桌面歌词开关): 同一轮事件里的变化合成一条 PropertiesChanged
    void markDirty();

signals:
    void seeked(qint64 positionUs);

private:
    const LibraryTrack *track() const;
    QDBusObjectPath trackPath() const;
    QVariantMap changing() const;
    void flush();
    void onPosition();

    Player *player_;
    Library *lib_;
    Hooks hooks_;
    QString service_;
    QVariantMap sent_; // 上次 PropertiesChanged 发出的值, 只发有变化的
    bool flushQueued_ = false;
    // 上次的位置样本: 位置偏离按时间外推超过阈值就是跳转 (界面拖动, 浮窗重来, 换歌, 卡顿)
    QElapsedTimer clock_;
    qint64 lastPos_ = 0;
    qint64 lastAt_ = 0;
    bool lastPlaying_ = false;
};

} // namespace hxdl
