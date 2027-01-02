#include "app/app.h"

#include "app/app_names.h"
#include "app/controller.h"
#include "app/lyrics_session.h"
#include "app/migrate.h"
#include "app/remote.h"
#include "app/shots.h"
#include "app/tray.h"
#include "library/library.h"
#include "mpris/mpris.h"
#include "player/player.h"
#include "ui/cache_info.h"
#include "ui/perf_monitor.h"
#include "ui/perf_trace.h"
#include "ui/track_model.h"
#include "update/updater.h"
#include "write/writer.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QMenu>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QVariantMap>
#include <QWindow>

namespace hxdl {

namespace {

QString serverName() {
    return kAppId + QLatin1Char('-') + qEnvironmentVariable("USER", QStringLiteral("user"));
}

} // namespace

App::App(AppOptions opt, QObject *parent) : QObject(parent), opt_(std::move(opt)) {
    ctl_ = std::make_unique<Controller>(opt_.overlay);
    const QString cache =
        QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QLatin1Char('/') + kAppId;
    // 网络都不通时的最后来源, 也让本机已有的音频免下载
    QStringList repos;
    for (const char *rel : {"/Loli/code/HXLoLis/blog/HXLoLi-Music", "/Loli/code/HXLoLis/HXLoLi-Music"})
        repos << QDir::homePath() + QLatin1String(rel);
    const PlayerPrefs prefs = loadPlayerPrefs();
    lib_ = std::make_unique<Library>(cache, repos, prefs.musicDirs);
    PerfTrace::instance()->watchLibraryBegin(lib_.get());
    player_ = std::make_unique<Player>(lib_.get());

    SessionOptions so;
    so.port = opt_.overlay.port;
    so.maxFps = opt_.overlay.maxFps;
    so.maxCanvasScale = canvasScaleCap(opt_.overlay.quality);
    so.cacheRoot = cache;
    so.localMusicRoots = repos;
    session_ = std::make_unique<LyricsSession>(ctl_->hub(), so);
    player_->setLyricsSink([s = session_.get()](const proto::Message &m) { s->feed(m, Source::Player); });

    connect(ctl_.get(), &Controller::stateChanged, session_.get(), &LyricsSession::windowChanged);
    connect(ctl_->hub(), &OverlayHub::exposedChanged, session_.get(), &LyricsSession::windowChanged);
    connect(ctl_.get(), &Controller::stateChanged, this, &App::overlayChanged);
    connect(ctl_->hub(), &OverlayHub::controlClicked, this, &App::onControl);
    connect(ctl_->hub(), &OverlayHub::contextMenuRequested, this, &App::popupContextMenu);
    connect(session_.get(), &LyricsSession::phaseChanged, this, [this](Phase p) {
        lyricsPhase_ = QString::fromLatin1(phaseName(p));
        emit lyricsPhaseChanged();
    });
    connect(lib_.get(), &Library::status, this, [this](const QString &s) {
        libraryStatus_ = s;
        emit libraryStatusChanged();
    });
    for (auto sig : {&Player::trackChanged, &Player::playingChanged, &Player::lyricChanged})
        connect(player_.get(), sig, this, &App::syncNowPlaying);

    model_ = std::make_unique<TrackModel>(lib_.get(), player_.get());
    filter_ = std::make_unique<TrackFilter>(model_.get(), lib_.get(), player_.get());
    perf_ = std::make_unique<PerfMonitor>(session_.get());
    cache_ = std::make_unique<CacheInfo>(cache);
    PerfTrace::instance()->watchLibraryEnd(lib_.get());

    UpdaterOptions uo;
    uo.currentVersion = QCoreApplication::applicationVersion();
    uo.appImage = qEnvironmentVariable("APPIMAGE");
    uo.releaseUrl = Updater::defaultReleaseUrl();
    uo.desktopFiles = {autostartPath(), QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation) +
                                            QLatin1Char('/') + kAppId + QStringLiteral(".desktop")};
    updater_ = std::make_unique<Updater>(uo, loadUpdatePrefs());
    // 只读 write.json; 编辑器网页 (QtWebEngine) 要等写作页第一次打开才建
    writer_ = std::make_unique<write::Writer>();
    connect(updater_.get(), &Updater::prefsChanged, this, [this] { saveUpdatePrefs(updater_->prefs()); });
    connect(updater_.get(), &Updater::restartRequested, this, &App::relaunch);
    connect(updater_.get(), &Updater::changed, this, [this] {
        // 旧文件已挪进 .old, 之后写自启动项与重启都用新文件
        if (updater_->stateValue() == Updater::State::Ready)
            qputenv("APPIMAGE", QFile::encodeName(updater_->installedPath()));
    });
}

App::~App() {
    player_->setLyricsSink({});
    perf_->setActive(false);
    if (engine_)
        engine_.reset();
}

std::optional<QByteArray> App::handOffToRunning(const QByteArray &command, int replyWaitMs) {
    return CommandServer::send(serverName(), command, replyWaitMs);
}

void App::listenForHandOff() {
    server_ = new CommandServer(serverName(), [this](const QByteArray &line) { return runCommand(line); }, this);
    // 灵动岛的歌词行: 连着不断, 先给当前行, 之后每换一句推一行
    LyricFeed *feed = session_->lyricFeed();
    server_->setWatch(QByteArrayLiteral("lyrics watch"), [feed] { return feed->snapshot(); });
    connect(feed, &LyricFeed::changed, server_, [this, feed] { server_->broadcast(feed->snapshot()); });
    if (!server_->listen())
        qWarning("[app] single-instance server: %s", qPrintable(server_->errorString()));
}

QByteArray App::runCommand(const QByteArray &line) {
    qInfo("[app] command: %s", line.constData());
    if (const auto lyrics = parseLyricsCommand(line)) {
        // 同托盘的「显示桌面歌词」: 托盘勾选与 MPRIS 的 hxloli:lyricsShown 都跟着 overlayChanged 走
        const bool on = lyricsShownAfter(*lyrics, overlayShown());
        if (on != overlayShown())
            setOverlayShown(on);
        return lyricsReply(on);
    }
    if (line == "show")
        showMain();
    else if (line == "toggle")
        player_->toggle();
    else if (line == "next")
        player_->next();
    else if (line == "prev")
        player_->prev();
    else if (line.startsWith("play "))
        player_->playIndex(line.mid(5).toInt());
    else if (line.startsWith("seek "))
        player_->seek(line.mid(5).toLongLong());
    else if (line == "write" || line.startsWith("write ")) {
        // write {"new": 类型, "title": 标题} 或 {"open": 相对仓库的路径}
        const QJsonObject o = QJsonDocument::fromJson(line.mid(6)).object();
        openWriter();
        if (o.contains(QStringLiteral("new")))
            writer_->requestNew(o[QStringLiteral("new")].toString(), o[QStringLiteral("title")].toString());
        else if (o.contains(QStringLiteral("open")))
            writer_->requestOpen(o[QStringLiteral("open")].toString());
    }
    return {};
}

void App::start() {
    listenForHandOff();
    ctl_->start();
    if (opt_.tray)
        tray_ = std::make_unique<Tray>(this);
    // 媒体键与 Plasma 媒体小部件; 网页驱动歌词时网页的播放由浏览器自己的 MPRIS 管, 这里只代表本机播放器
    mpris_ = std::make_unique<Mpris>(
        player_.get(), lib_.get(),
        Mpris::Hooks{[this] { showMain(); }, [this] { quit(); }, [this] { return overlayShown(); }});
    connect(this, &App::overlayChanged, mpris_.get(), &Mpris::markDirty);
    // 首屏只有博客曲库; 上次放的是本地歌时 restore 要它, 才在启动时扫本地
    lib_->refresh();
    if (player_->prefs().lastTrackId.startsWith(QLatin1String("local-")))
        lib_->loadLocal();
    if (!opt_.startHidden)
        showMain();
    updater_->checkOnStartup();
}

void App::showMain() {
    if (!engine_) {
        engine_ = std::make_unique<QQmlApplicationEngine>();
        QQmlContext *ctx = engine_->rootContext();
        ctx->setContextProperty(QStringLiteral("app"), this);
        ctx->setContextProperty(QStringLiteral("player"), player_.get());
        ctx->setContextProperty(QStringLiteral("tracks"), filter_.get());
        ctx->setContextProperty(QStringLiteral("perf"), perf_.get());
        ctx->setContextProperty(QStringLiteral("cache"), cache_.get());
        ctx->setContextProperty(QStringLiteral("updater"), updater_.get());
        ctx->setContextProperty(QStringLiteral("writer"), writer_.get());
        ctx->setContextProperty(QStringLiteral("perfTrace"), PerfTrace::instance());
        engine_->loadFromModule("HxMusic", "Main");
        if (engine_->rootObjects().isEmpty()) {
            qWarning("[app] main window failed to load");
            engine_.reset();
            return;
        }
        if (auto *w = qobject_cast<QQuickWindow *>(engine_->rootObjects().constFirst()))
            PerfTrace::instance()->attach(w);
        startShots(engine_.get());
    }
    if (auto *w = qobject_cast<QQuickWindow *>(engine_->rootObjects().constFirst())) {
        w->show();
        w->raise();
        w->requestActivate();
    }
}

void App::openWriter() {
    showMain();
    emit writerRequested();
}

void App::quit() {
    // 发布到一半退出会中止并删掉临时 worktree: 先把写作页叫出来, 由用户等它完成或取消
    if (writer_->busy()) {
        openWriter();
        emit writer_->toast(QStringLiteral("正在发布, 等它完成或先取消发布再退出"), true);
        return;
    }
    player_->savePrefs();
    QCoreApplication::quit();
}

void App::relaunch(const QString &path) {
    bool visible = false;
    if (engine_ && !engine_->rootObjects().isEmpty())
        if (auto *w = qobject_cast<QWindow *>(engine_->rootObjects().constFirst()))
            visible = w->isVisible();
    // AppRun 设的这些指向旧的挂载点, 本进程退出后就失效
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    for (const char *k : {"APPIMAGE", "APPDIR", "ARGV0", "OWD", "QT_PLUGIN_PATH", "QML_IMPORT_PATH", "QML2_IMPORT_PATH",
                          "QTWEBENGINEPROCESS_PATH", "QTWEBENGINE_RESOURCES_PATH", "QTWEBENGINE_LOCALES_PATH"})
        env.remove(QString::fromLatin1(k));
    QProcess p;
    p.setProcessEnvironment(env);
    p.setProgram(QStringLiteral("/bin/sh"));
    // 最多等 20 秒
    QStringList args{
        QStringLiteral("-c"),
        QStringLiteral("i=0; while kill -0 \"$1\" 2>/dev/null && [ $i -lt 100 ]; do sleep 0.2; i=$((i+1)); "
                       "done; shift; exec \"$@\""),
        QStringLiteral("sh"), QString::number(QCoreApplication::applicationPid()), path};
    if (!visible)
        args << QStringLiteral("--hidden");
    p.setArguments(args);
    if (!p.startDetached()) {
        qWarning("[app] cannot start %s", qPrintable(path));
        return;
    }
    qInfo("[app] restarting into %s", qPrintable(path));
    quit();
}

void App::onControl(Control c) {
    switch (c) {
    case Control::Prev: player_->prev(); return;
    case Control::Toggle: player_->toggle(); return;
    case Control::Next: player_->next(); return;
    case Control::Reset: player_->seek(0); return;
    case Control::OffsetBack:
    case Control::OffsetForward: {
        // 同 HX-Music lyricAddOffset(±500): 歌词时间 = 播放位置 + 偏移
        const double ms = player_->addLyricOffset(c == Control::OffsetBack ? -500 : 500);
        ctl_->hub()->flash(QStringLiteral("歌词偏移 %1%2 s")
                               .arg(ms > 0 ? QStringLiteral("+") : QString())
                               .arg(ms / 1000.0, 0, 'f', 1));
        return;
    }
    case Control::Lock: setLocked(!locked()); return;
    case Control::Center: ctl_->centerHorizontally(); return;
    case Control::Fullscreen: ctl_->toggleFullscreen(); return;
    case Control::Close: setOverlayShown(false); return;
    }
}

// 浮窗右键菜单: 选歌 (按番剧 / 目录分组), 歌词版本, 打开播放器
void App::popupContextMenu(QWindow *w, QPoint pos) {
    songMenu_ = std::make_unique<QMenu>();
    const auto &all = lib_->tracks();
    QMenu *songs = songMenu_->addMenu(QStringLiteral("选歌"));
    QMap<QString, QMenu *> groups;
    for (int i = 0; i < all.size(); ++i) {
        const LibraryTrack &t = all[i];
        const QString g = (t.origin == Origin::Local ? QStringLiteral("本地 · ") : QString()) + t.group;
        QMenu *&sub = groups[g];
        if (!sub)
            sub = new QMenu(g, songs);
        QAction *a = sub->addAction(t.artist.isEmpty() ? t.title : t.title + QStringLiteral(" - ") + t.artist);
        a->setCheckable(true);
        a->setChecked(i == player_->current());
        connect(a, &QAction::triggered, this, [this, i] { player_->playIndex(i); });
    }
    for (QMenu *m : std::as_const(groups))
        songs->addMenu(m);
    songs->setEnabled(!groups.isEmpty());

    const QStringList labels = player_->lyricLabels();
    QMenu *lyrics = songMenu_->addMenu(QStringLiteral("歌词版本"));
    for (int i = 0; i < labels.size(); ++i) {
        QAction *a = lyrics->addAction(labels[i]);
        a->setCheckable(true);
        a->setChecked(i == player_->lyricIndex());
        connect(a, &QAction::triggered, this, [this, i] { player_->setLyricIndex(i); });
    }
    lyrics->setEnabled(labels.size() > 1);
    songMenu_->addSeparator();
    songMenu_->addAction(QStringLiteral("裁到歌词大小 (双击空白处同样)"), ctl_.get(), &Controller::fitToLyrics);
    QAction *aspect = songMenu_->addAction(QStringLiteral("缩放时锁定比例"));
    aspect->setCheckable(true);
    aspect->setChecked(ctl_->config().keepAspect);
    connect(aspect, &QAction::toggled, this, [this](bool on) { ctl_->setKeepAspect(on); });
    songMenu_->addAction(QStringLiteral("打开播放器"), this, &App::showMain);
    songMenu_->addAction(QStringLiteral("锁定"), this, [this] { setLocked(true); });
    // 菜单要以浮窗 (layer surface) 为父才能在 Wayland 上作为 popup 弹出
    songMenu_->winId();
    songMenu_->windowHandle()->setTransientParent(w);
    songMenu_->popup(w->mapToGlobal(pos));
}

void App::syncNowPlaying() {
    const QString who = player_->artist();
    ctl_->hub()->setNowPlaying(who.isEmpty() ? player_->title() : player_->title() + QStringLiteral(" - ") + who,
                               player_->playing());
}

bool App::overlayShown() const {
    return ctl_->config().shown;
}

void App::setOverlayShown(bool on) {
    ctl_->setShown(on);
    emit overlayChanged();
}

bool App::locked() const {
    return ctl_->config().locked;
}

void App::setLocked(bool on) {
    ctl_->setLocked(on);
    emit overlayChanged();
}

bool App::overlayLayer() const {
    return ctl_->config().overlayLayer;
}

void App::setOverlayLayer(bool on) {
    ctl_->setOverlayLayer(on);
    emit overlayChanged();
}

int App::renderQuality() const {
    return ctl_->config().quality;
}

void App::setRenderQuality(int q) {
    ctl_->setQuality(q);
    session_->setMaxCanvasScale(canvasScaleCap(ctl_->config().quality));
    emit overlayChanged();
}

QString App::themeMode() const {
    return ctl_->config().themeMode;
}

void App::setThemeMode(const QString &mode) {
    const QString before = ctl_->config().themeMode;
    ctl_->setThemeMode(mode);
    if (ctl_->config().themeMode != before)
        emit themeModeChanged();
}

QString App::overlayScreen() const {
    return ctl_->currentConnector();
}

QStringList App::musicDirs() const {
    return lib_->musicDirs();
}

void App::addMusicDir(const QUrl &dir) {
    const QString path = dir.isLocalFile() ? dir.toLocalFile() : dir.toString();
    QStringList dirs = lib_->musicDirs();
    if (path.isEmpty() || dirs.contains(path))
        return;
    dirs << path;
    lib_->setMusicDirs(dirs);
    player_->prefs().musicDirs = dirs;
    player_->savePrefs();
    emit musicDirsChanged();
}

QString App::homeDir() const {
    return QDir::homePath();
}

QVariantList App::musicPlaces() const {
    QVariantList out;
    QStringList seen;
    auto add = [&](const QString &name, const QString &path, bool music) {
        if (path.isEmpty() || seen.contains(path) || !QFileInfo(path).isDir())
            return;
        seen << path;
        out << QVariantMap{
            {QStringLiteral("name"), name}, {QStringLiteral("path"), path}, {QStringLiteral("mark"), music}};
    };
    add(QStringLiteral("主目录"), QDir::homePath(), false);
    add(QStringLiteral("音乐"), QStandardPaths::writableLocation(QStandardPaths::MusicLocation), true);
    for (const QString &d : lib_->musicDirs())
        add(QFileInfo(d).fileName(), d, true);
    add(QStringLiteral("下载"), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation), false);
    add(QStringLiteral("桌面"), QStandardPaths::writableLocation(QStandardPaths::DesktopLocation), false);
    add(QStringLiteral("根目录"), QStringLiteral("/"), false);
    return out;
}

void App::removeMusicDir(int i) {
    QStringList dirs = lib_->musicDirs();
    if (i < 0 || i >= dirs.size())
        return;
    dirs.removeAt(i);
    lib_->setMusicDirs(dirs);
    player_->prefs().musicDirs = dirs;
    player_->savePrefs();
    emit musicDirsChanged();
}

void App::refreshLibrary() {
    lib_->refresh(true);
}

bool App::autostart() const {
    return QFileInfo::exists(autostartPath());
}

void App::setAutostart(bool on) {
    if (on == autostart())
        return;
    if (!on)
        QFile::remove(autostartPath());
    else
        writeAutostartEntry(autostartPath());
    emit autostartChanged();
}

QString App::version() const {
    return QCoreApplication::applicationVersion();
}

} // namespace hxdl
