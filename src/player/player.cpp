#include "player/player.h"

#include "app/app_names.h"

#include <QAudioOutput>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaPlayer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>
#include <cstdlib>
#include <memory>

namespace hxdl {

namespace {

// 博客站点上的兜底字体, 与 DeskLyricsToggle.tsx 的 useBaseUrl('/music/ass-worker/default.woff2') 相同
const QString kFallbackFont = QStringLiteral("https://km.woa.qzz.io/music/ass-worker/default.woff2");
constexpr int kHeartbeatMs = 2000;
// QMediaPlayer::position() 有几十毫秒的抖动; 偏离单调时钟外推超过这么多才重发样本
constexpr qint64 kResyncMs = 120;
// 上一首: 放过这么久就回到开头
constexpr qint64 kRestartMs = 3000;

QString prefsPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1Char('/') + kAppId +
           QStringLiteral("/player.json");
}

} // namespace

PlayerPrefs loadPlayerPrefs() {
    PlayerPrefs p;
    p.musicDirs << QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    QFile f(prefsPath());
    if (!f.open(QIODevice::ReadOnly))
        return p;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    p.volume = std::clamp(o.value(QStringLiteral("volume")).toDouble(p.volume), 0.0, 1.0);
    p.mode = PlayMode(std::clamp(o.value(QStringLiteral("mode")).toInt(0), 0, 2));
    p.lossless = o.value(QStringLiteral("lossless")).toBool(false);
    p.lastTrackId = o.value(QStringLiteral("lastTrackId")).toString();
    p.lastPositionMs = qint64(o.value(QStringLiteral("lastPositionMs")).toDouble(0));
    p.offsetMs = o.value(QStringLiteral("offsetMs")).toDouble(0);
    if (o.contains(QStringLiteral("musicDirs"))) {
        p.musicDirs.clear();
        for (const QJsonValue &v : o.value(QStringLiteral("musicDirs")).toArray())
            p.musicDirs << v.toString();
    }
    const QJsonObject lc = o.value(QStringLiteral("lyricChoice")).toObject();
    for (auto it = lc.begin(); it != lc.end(); ++it)
        p.lyricChoice.insert(it.key(), it.value().toString());
    return p;
}

bool savePlayerPrefs(const PlayerPrefs &p) {
    QJsonObject lc;
    for (auto it = p.lyricChoice.begin(); it != p.lyricChoice.end(); ++it)
        lc.insert(it.key(), it.value());
    const QJsonObject o{
        {QStringLiteral("version"), 1},
        {QStringLiteral("volume"), p.volume},
        {QStringLiteral("mode"), int(p.mode)},
        {QStringLiteral("lossless"), p.lossless},
        {QStringLiteral("lastTrackId"), p.lastTrackId},
        {QStringLiteral("lastPositionMs"), double(p.lastPositionMs)},
        {QStringLiteral("offsetMs"), p.offsetMs},
        {QStringLiteral("musicDirs"), QJsonArray::fromStringList(p.musicDirs)},
        {QStringLiteral("lyricChoice"), lc},
    };
    const QString path = prefsPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    return f.commit();
}

Player::Player(Library *lib, QObject *parent)
    : QObject(parent), lib_(lib), mp_(new QMediaPlayer(this)), out_(new QAudioOutput(this)),
      meter_(new LevelMeter(mp_, this)), nam_(new QNetworkAccessManager(this)), prefs_(loadPlayerPrefs()) {
    mp_->setAudioOutput(out_);
    out_->setVolume(float(prefs_.volume));

    heartbeat_.setInterval(kHeartbeatMs);
    connect(&heartbeat_, &QTimer::timeout, this, [this] {
        const qint64 expected = anchorPos_ + (QDateTime::currentMSecsSinceEpoch() - anchorAt_);
        if (std::abs(mp_->position() - expected) > kResyncMs)
            sendState(false);
    });
    saveTimer_.setSingleShot(true);
    saveTimer_.setInterval(2000);
    connect(&saveTimer_, &QTimer::timeout, this, &Player::savePrefs);

    connect(mp_, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState s) {
        if (s == QMediaPlayer::PlayingState) {
            heartbeat_.start();
            uiTick_.start();
        } else {
            heartbeat_.stop();
            uiTick_.stop();
        }
        emit positionChanged();
        sendState(false);
        saveTimer_.start();
        emit playingChanged();
    });
    uiTick_.setInterval(250);
    connect(&uiTick_, &QTimer::timeout, this, &Player::positionChanged);
    connect(mp_, &QMediaPlayer::durationChanged, this, &Player::durationChanged);
    connect(mp_, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus st) {
        if (st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferedMedia) {
            if (pendingSeek_ > 0)
                mp_->setPosition(pendingSeek_);
            pendingSeek_ = -1;
            if (pendingPlay_)
                mp_->play();
            pendingPlay_ = false;
            setStatus(QString());
            sendState(true);
        } else if (st == QMediaPlayer::EndOfMedia) {
            if (prefs_.mode == PlayMode::Single) {
                mp_->setPosition(0);
                mp_->play();
            } else {
                next();
            }
        } else if (st == QMediaPlayer::InvalidMedia) {
            setStatus(QStringLiteral("无法播放: ") + mp_->errorString());
        }
    });
    connect(lib_, &Library::changed, this, &Player::onLibraryChanged);
    connect(lib_, &Library::appended, this, &Player::onLibraryChanged);
}

Player::~Player() {
    savePrefs();
}

void Player::savePrefs() {
    if (const auto *t = track()) {
        prefs_.lastTrackId = t->id;
        prefs_.lastPositionMs = mp_->position();
    }
    savePlayerPrefs(prefs_);
}

const LibraryTrack *Player::track() const {
    const auto &all = lib_->tracks();
    return current_ >= 0 && current_ < all.size() ? &all[current_] : nullptr;
}

QString Player::title() const {
    const auto *t = track();
    return t ? t->title : kDisplayName;
}

QString Player::artist() const {
    const auto *t = track();
    return t ? t->artist : QString();
}

QUrl Player::cover() const {
    const auto *t = track();
    return t ? lib_->coverUrl(*t) : QUrl();
}

QStringList Player::lyricLabels() const {
    QStringList out;
    if (const auto *t = track())
        for (const LyricRef &l : t->lyrics)
            out << l.label;
    return out;
}

int Player::lyricIndex() const {
    const auto *t = track();
    if (!t)
        return -1;
    const QString key = prefs_.lyricChoice.value(t->id);
    for (int i = 0; i < t->lyrics.size(); ++i)
        if (t->lyrics[i].key == key)
            return i;
    return t->lyrics.isEmpty() ? -1 : 0;
}

bool Player::playing() const {
    return mp_->playbackState() == QMediaPlayer::PlayingState;
}

qint64 Player::position() const {
    return mp_->position();
}

qint64 Player::duration() const {
    return mp_->duration();
}

void Player::onLibraryChanged() {
    // 曲库刷新后下标会变, 按 id 找回当前曲目
    if (!currentId_.isEmpty()) {
        const int i = lib_->indexOf(currentId_);
        if (i != current_) {
            current_ = i;
            emit trackChanged();
            emit lyricChanged();
        }
    } else if (!prefs_.lastTrackId.isEmpty()) {
        restore();
    }
}

void Player::restore() {
    const int i = lib_->indexOf(prefs_.lastTrackId);
    if (i < 0 || !currentId_.isEmpty())
        return;
    open(i, false, prefs_.lastPositionMs);
}

void Player::playIndex(int libIndex, const QList<int> &queue) {
    const auto &all = lib_->tracks();
    if (libIndex < 0 || libIndex >= all.size())
        return;
    queue_.clear();
    for (int i : queue)
        if (i >= 0 && i < all.size())
            queue_ << all[i].id;
    open(libIndex, true, 0);
}

int Player::step(int dir) const {
    const auto &all = lib_->tracks();
    QList<int> q;
    for (const QString &id : queue_) {
        const int i = lib_->indexOf(id);
        if (i >= 0)
            q << i;
    }
    if (q.isEmpty())
        for (int i = 0; i < all.size(); ++i)
            q << i;
    if (q.isEmpty())
        return -1;
    if (prefs_.mode == PlayMode::Shuffle && q.size() > 1) {
        int pick = current_;
        while (pick == current_)
            pick = q[int(QRandomGenerator::global()->bounded(q.size()))];
        return pick;
    }
    const int pos = int(q.indexOf(current_));
    if (pos < 0)
        return q.first();
    return q[(pos + dir + int(q.size())) % int(q.size())];
}

void Player::toggle() {
    if (current_ < 0) {
        if (!lib_->tracks().isEmpty())
            playIndex(0);
        return;
    }
    if (playing())
        mp_->pause();
    else
        mp_->play();
}

void Player::next() {
    const int i = step(+1);
    if (i >= 0)
        open(i, true, 0);
}

void Player::prev() {
    if (mp_->position() > kRestartMs) {
        seek(0);
        return;
    }
    const int i = step(-1);
    if (i >= 0)
        open(i, true, 0);
}

void Player::seek(qint64 ms) {
    ms = std::max<qint64>(0, ms);
    mp_->setPosition(ms);
    sendState(true, ms);
    emit positionChanged();
}

void Player::setLyricIndex(int i) {
    const auto *t = track();
    if (!t || i < 0 || i >= t->lyrics.size() || i == lyricIndex())
        return;
    prefs_.lyricChoice.insert(t->id, t->lyrics[i].key);
    saveTimer_.start();
    emit lyricChanged();
    sendTrack();
    sendState(true);
}

void Player::cycleLyric() {
    const auto *t = track();
    if (t && t->lyrics.size() > 1)
        setLyricIndex((lyricIndex() + 1) % int(t->lyrics.size()));
}

void Player::cycleMode() {
    prefs_.mode = PlayMode((int(prefs_.mode) + 1) % 3);
    saveTimer_.start();
    emit modeChanged();
}

double Player::addLyricOffset(double ms) {
    prefs_.offsetMs = ms == 0 ? 0 : prefs_.offsetMs + ms; // 0 表示清零
    emit lyricOffsetChanged();
    saveTimer_.start();
    sendState(false);
    return prefs_.offsetMs;
}

void Player::setVolume(double v) {
    v = std::clamp(v, 0.0, 1.0);
    if (qFuzzyCompare(v, prefs_.volume))
        return;
    prefs_.volume = v;
    out_->setVolume(float(v));
    saveTimer_.start();
    emit volumeChanged();
}

void Player::setLossless(bool on) {
    if (on == prefs_.lossless)
        return;
    prefs_.lossless = on;
    saveTimer_.start();
    emit losslessChanged();
}

QString Player::audioRel(const LibraryTrack &t) const {
    return !prefs_.lossless && !t.audioWeb.isEmpty() ? t.audioWeb : t.audio;
}

void Player::open(int libIndex, bool autoplay, qint64 startMs) {
    if (dl_) {
        dl_->abort();
        dl_ = nullptr;
    }
    mp_->stop();
    current_ = libIndex;
    const LibraryTrack &t = lib_->tracks()[libIndex];
    currentId_ = t.id;
    prefs_.lastTrackId = t.id;
    saveTimer_.start();
    setBuffering(-1);
    emit trackChanged();
    emit lyricChanged();
    sendTrack();
    qInfo("[player] open %s - %s (%s)", qPrintable(t.artist), qPrintable(t.title), qPrintable(t.id));

    if (t.origin == Origin::Local) {
        startSource(QUrl::fromLocalFile(t.audio), autoplay, startMs);
        return;
    }
    const QString rel = audioRel(t);
    if (const QString repo = lib_->repoFile(rel); !repo.isEmpty()) {
        startSource(QUrl::fromLocalFile(repo), autoplay, startMs);
        return;
    }
    // 音乐 CF 对 Range 回整文件, 流式播放没法拖进度; 整首下到缓存再放, 第二次直接读盘
    const QString dest = lib_->cacheRoot() + QStringLiteral("/audio") + rel;
    if (QFileInfo(dest).size() > 0) {
        startSource(QUrl::fromLocalFile(dest), autoplay, startMs);
        return;
    }
    download(t, rel, dest, autoplay, startMs, false);
}

void Player::download(const LibraryTrack &t, const QString &rel, const QString &dest, bool autoplay, qint64 startMs,
                      bool jsdelivr) {
    const QUrl url = jsdelivr ? lib_->jsdelivrUrl(rel) : lib_->remoteUrl(rel);
    if (!url.isValid()) {
        setStatus(QStringLiteral("取不到音频: 没有可用的节点"));
        return;
    }
    QDir().mkpath(QFileInfo(dest).absolutePath());
    auto file = std::make_shared<QSaveFile>(dest);
    if (!file->open(QIODevice::WriteOnly)) {
        setStatus(QStringLiteral("缓存目录不可写"));
        return;
    }
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, kAppId);
    QNetworkReply *reply = nam_->get(req);
    dl_ = reply;
    setStatus(QStringLiteral("缓冲中"));
    setBuffering(0);
    const QString id = t.id;
    connect(reply, &QNetworkReply::readyRead, this, [reply, file] { file->write(reply->readAll()); });
    connect(reply, &QNetworkReply::downloadProgress, this, [this, reply](qint64 got, qint64 total) {
        if (reply == dl_ && total > 0)
            setBuffering(double(got) / double(total));
    });
    connect(reply, &QNetworkReply::finished, this, [=, this] {
        reply->deleteLater();
        if (reply != dl_)
            return; // 已经换歌
        dl_ = nullptr;
        setBuffering(-1);
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() == QNetworkReply::NoError && status == 200) {
            file->write(reply->readAll());
            if (file->commit() && currentId_ == id) {
                startSource(QUrl::fromLocalFile(dest), autoplay, startMs);
                return;
            }
        }
        file->cancelWriting();
        qWarning("[player] download %s failed: %d %s", qPrintable(url.toString()), status,
                 qPrintable(reply->errorString()));
        const int i = lib_->indexOf(id);
        if (!jsdelivr && i >= 0)
            download(lib_->tracks()[i], rel, dest, autoplay, startMs, true);
        else
            setStatus(QStringLiteral("取不到音频: ") + reply->errorString());
    });
}

void Player::startSource(const QUrl &url, bool autoplay, qint64 startMs) {
    // 同一个文件再放一次: QMediaPlayer 不会再报 LoadedMedia, 直接开始
    if (mp_->source() == url && mp_->mediaStatus() != QMediaPlayer::NoMedia &&
        mp_->mediaStatus() != QMediaPlayer::LoadingMedia && mp_->mediaStatus() != QMediaPlayer::InvalidMedia) {
        mp_->setPosition(std::max<qint64>(0, startMs));
        if (autoplay)
            mp_->play();
        sendState(true, std::max<qint64>(0, startMs));
        return;
    }
    pendingSeek_ = startMs;
    pendingPlay_ = autoplay;
    mp_->setSource(url);
}

void Player::sendTrack() {
    if (!sink_)
        return;
    const auto *t = track();
    const int li = lyricIndex();
    if (!t || li < 0) {
        sink_(proto::Stop{QStringLiteral("no-lyric")});
        return;
    }
    const LyricRef &l = t->lyrics[li];
    proto::Track m;
    m.trackId = t->id;
    m.lyricKey = l.key;
    m.title = t->title;
    m.artist = t->artist;
    m.fallbackFontUrl = kFallbackFont;
    m.offsetMs = prefs_.offsetMs;
    if (t->origin == Origin::Local) {
        m.cdnTag = QStringLiteral("local");
        m.localAss = l.assPath;
        m.assPath = l.assPath;
    } else {
        m.detailId = l.detailId;
        m.assPath = l.assPath;
        m.cdnTag = lib_->remote().tag;
        m.cdn = lib_->remote().cdn;
    }
    sink_(m);
}

void Player::sendState(bool seek, qint64 atMs) {
    if (!sink_ || !track())
        return;
    proto::State s;
    s.playing = playing();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    anchorPos_ = atMs >= 0 ? atMs : mp_->position();
    anchorAt_ = now;
    s.positionMs = double(anchorPos_);
    s.rate = mp_->playbackRate();
    s.sentAtEpochMs = double(now);
    s.offsetMs = prefs_.offsetMs;
    s.seek = seek;
    sink_(s);
}

void Player::setStatus(const QString &s) {
    if (s == status_)
        return;
    status_ = s;
    if (!s.isEmpty())
        qInfo("[player] %s", qPrintable(s));
    emit statusChanged();
}

void Player::setBuffering(double b) {
    if (qFuzzyCompare(b + 2, buffering_ + 2))
        return;
    buffering_ = b;
    emit bufferingChanged();
}

} // namespace hxdl
