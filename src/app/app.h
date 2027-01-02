// 应用总装: 曲库, 播放器, 歌词会话, 浮层控制, 托盘与主窗口; 也是主窗口 QML 里的 app 对象
#pragma once

#include "app/config.h"

#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <memory>
#include <optional>

class QQmlApplicationEngine;
class QMenu;
class QWindow;

namespace hxdl {

class CommandServer;
class Controller;
class Library;
class LyricsSession;
class Mpris;
class Player;
class Tray;
class TrackModel;
class TrackFilter;
class Updater;
class PerfMonitor;
class CacheInfo;
enum class Control;
namespace write {
class Writer;
}

struct AppOptions {
    OverlayConfig overlay;
    bool tray = true;
    bool startHidden = false;
};

class App : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool overlayShown READ overlayShown WRITE setOverlayShown NOTIFY overlayChanged)
    Q_PROPERTY(bool locked READ locked WRITE setLocked NOTIFY overlayChanged)
    Q_PROPERTY(QString overlayScreen READ overlayScreen NOTIFY overlayChanged)
    Q_PROPERTY(QStringList musicDirs READ musicDirs NOTIFY musicDirsChanged)
    Q_PROPERTY(QString libraryStatus READ libraryStatus NOTIFY libraryStatusChanged)
    Q_PROPERTY(QString lyricsPhase READ lyricsPhase NOTIFY lyricsPhaseChanged)
    Q_PROPERTY(bool autostart READ autostart WRITE setAutostart NOTIFY autostartChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool overlayLayer READ overlayLayer WRITE setOverlayLayer NOTIFY overlayChanged)
    Q_PROPERTY(int renderQuality READ renderQuality WRITE setRenderQuality NOTIFY overlayChanged)
    // 主窗口明暗 system / light / dark, 存在 config.json
    Q_PROPERTY(QString themeMode READ themeMode WRITE setThemeMode NOTIFY themeModeChanged)
public:
    explicit App(AppOptions opt, QObject *parent = nullptr);
    ~App() override;

    // 已有实例在跑时把命令 (show / toggle / next / prev / play <序号> / seek <毫秒> / write <JSON> /
    // lyrics on|off|toggle / lyrics?) 交给它; lyrics watch 是灵动岛的订阅, 不经这里; 没有实例返回 nullopt,
    // 否则是它的回答 (replyWaitMs 为 0 时不等, 为空)
    static std::optional<QByteArray> handOffToRunning(const QByteArray &command, int replyWaitMs = 0);

    void start();
    Q_INVOKABLE void showMain();
    Q_INVOKABLE void addMusicDir(const QUrl &dir);
    // 自绘文件夹选择器用: 主目录与常用位置 [{name, path, mark}], mark 为音乐目录
    Q_INVOKABLE QString homeDir() const;
    Q_INVOKABLE QVariantList musicPlaces() const;
    Q_INVOKABLE void removeMusicDir(int i);
    Q_INVOKABLE void refreshLibrary();
    // 显示主窗口并切到写作页
    Q_INVOKABLE void openWriter();
    Q_INVOKABLE void quit();
    // 本进程收到的命令, 与 handOffToRunning 交来的一样; 返回要回给发命令一方的一行 (lyrics 命令回 on 或 off)
    QByteArray runCommand(const QByteArray &line);

    bool overlayShown() const;
    void setOverlayShown(bool on);
    bool locked() const;
    bool overlayLayer() const;
    void setOverlayLayer(bool on);
    int renderQuality() const;
    void setRenderQuality(int q);
    QString themeMode() const;
    void setThemeMode(const QString &mode);
    void setLocked(bool on);
    QString overlayScreen() const;
    QStringList musicDirs() const;
    QString libraryStatus() const { return libraryStatus_; }
    QString lyricsPhase() const { return lyricsPhase_; }
    bool autostart() const;
    void setAutostart(bool on);
    QString version() const;

    Player *player() const { return player_.get(); }
    Controller *controller() const { return ctl_.get(); }
    Updater *updater() const { return updater_.get(); }

signals:
    void overlayChanged();
    void musicDirsChanged();
    void libraryStatusChanged();
    void lyricsPhaseChanged();
    void autostartChanged();
    void themeModeChanged();
    void writerRequested();

private:
    void listenForHandOff();
    void onControl(Control c);
    void popupContextMenu(QWindow *w, QPoint pos);
    void syncNowPlaying();
    // 退出本进程, 等它退干净 (单实例套接字与博客端口都放开) 再启动 path
    void relaunch(const QString &path);

    AppOptions opt_;
    std::unique_ptr<Controller> ctl_;
    std::unique_ptr<Library> lib_;
    std::unique_ptr<Player> player_;
    std::unique_ptr<LyricsSession> session_;
    std::unique_ptr<TrackModel> model_;
    std::unique_ptr<TrackFilter> filter_;
    std::unique_ptr<PerfMonitor> perf_;
    std::unique_ptr<CacheInfo> cache_;
    std::unique_ptr<Updater> updater_;
    std::unique_ptr<write::Writer> writer_;
    std::unique_ptr<Tray> tray_;
    std::unique_ptr<QQmlApplicationEngine> engine_;
    std::unique_ptr<QMenu> songMenu_;
    std::unique_ptr<Mpris> mpris_; // 最后建, 最先拆: 它引用播放器与曲库
    CommandServer *server_ = nullptr;
    QString libraryStatus_;
    QString lyricsPhase_;
};

} // namespace hxdl
