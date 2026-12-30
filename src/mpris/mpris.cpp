#include "mpris/mpris.h"

#include "library/library.h"
#include "mpris/adaptors.h"
#include "player/player.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
#include <algorithm>
#include <cstdlib>

namespace hxdl {

namespace {

const QString kObjectPath = QStringLiteral("/org/mpris/MediaPlayer2");
const QString kService = QStringLiteral("org.mpris.MediaPlayer2.hxloli_studio");
const QString kPlayerIface = QStringLiteral("org.mpris.MediaPlayer2.Player");
const QString kNoTrack = QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack");
// 位置比外推多走或少走这么多才算跳转; 4 Hz 刷新的抖动远小于它
constexpr qint64 kSeekJumpMs = 1000;

} // namespace

Mpris::Mpris(Player *player, Library *lib, Hooks hooks, QObject *parent)
    : QObject(parent), player_(player), lib_(lib), hooks_(std::move(hooks)) {
    new MprisRootAdaptor(this);
    new MprisPlayerAdaptor(this);
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qWarning("[mpris] no session bus: %s", qPrintable(bus.lastError().message()));
        return;
    }
    if (!bus.registerObject(kObjectPath, this, QDBusConnection::ExportAdaptors)) {
        qWarning("[mpris] cannot register %s", qPrintable(kObjectPath));
        return;
    }
    // 名字被占 (另一份构建在跑) 时按规范加实例后缀
    service_ = kService;
    if (!bus.registerService(service_)) {
        service_ = kService + QStringLiteral(".instance") + QString::number(QCoreApplication::applicationPid());
        if (!bus.registerService(service_)) {
            qWarning("[mpris] cannot own %s: %s", qPrintable(service_), qPrintable(bus.lastError().message()));
            service_.clear();
            return;
        }
    }
    qInfo("[mpris] registered %s", qPrintable(service_));

    for (auto sig : {&Player::trackChanged, &Player::playingChanged, &Player::durationChanged, &Player::volumeChanged})
        connect(player_, sig, this, &Mpris::markDirty);
    connect(lib_, &Library::changed, this, &Mpris::markDirty);
    connect(lib_, &Library::appended, this, &Mpris::markDirty);
    connect(player_, &Player::positionChanged, this, &Mpris::onPosition);
    sent_ = changing();
    clock_.start();
    lastPos_ = player_->position();
    lastPlaying_ = player_->playing();
}

Mpris::~Mpris() {
    if (service_.isEmpty())
        return;
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.unregisterService(service_);
    bus.unregisterObject(kObjectPath);
}

void Mpris::raise() {
    if (hooks_.raise)
        hooks_.raise();
}

// 排队退出: 先让 D-Bus 回复发出去
void Mpris::quit() {
    if (hooks_.quit)
        QMetaObject::invokeMethod(this, hooks_.quit, Qt::QueuedConnection);
}

void Mpris::playPause() {
    player_->toggle();
}

void Mpris::play() {
    if (!player_->playing())
        player_->toggle();
}

void Mpris::pause() {
    if (player_->playing())
        player_->toggle();
}

// 播放器没有 "停止" 状态: 暂停并回到开头
void Mpris::stop() {
    pause();
    if (player_->current() >= 0)
        player_->seek(0);
}

void Mpris::next() {
    player_->next();
}

void Mpris::previous() {
    player_->prev();
}

void Mpris::seekBy(qint64 offsetUs) {
    if (!canSeek())
        return;
    const qint64 target = player_->position() + offsetUs / 1000;
    if (target >= player_->duration()) {
        player_->next();
        return;
    }
    player_->seek(std::max<qint64>(0, target));
}

void Mpris::setPosition(const QDBusObjectPath &track, qint64 positionUs) {
    const qint64 ms = positionUs / 1000;
    if (!canSeek() || track != trackPath() || ms < 0 || ms > player_->duration())
        return;
    player_->seek(ms);
}

const LibraryTrack *Mpris::track() const {
    const auto &all = lib_->tracks();
    const int i = player_->current();
    return i >= 0 && i < all.size() ? &all[i] : nullptr;
}

QDBusObjectPath Mpris::trackPath() const {
    const LibraryTrack *t = track();
    if (!t)
        return QDBusObjectPath(kNoTrack);
    // 曲目 id 含路径与非 ASCII 字符, 对象路径只许 [A-Za-z0-9_]
    const QByteArray h = QCryptographicHash::hash(t->id.toUtf8(), QCryptographicHash::Md5).toHex();
    return QDBusObjectPath(QStringLiteral("/org/hxloli/music/track/t") + QString::fromLatin1(h));
}

QString Mpris::playbackStatus() const {
    if (player_->current() < 0)
        return QStringLiteral("Stopped");
    return player_->playing() ? QStringLiteral("Playing") : QStringLiteral("Paused");
}

QVariantMap Mpris::metadata() const {
    QVariantMap m{{QStringLiteral("mpris:trackid"), QVariant::fromValue(trackPath())}};
    // 非标准键: 灵动岛据此在本播放器的卡片上放桌面歌词开关, 经单实例套接字发 lyrics on/off
    if (hooks_.lyricsShown)
        m.insert(QStringLiteral("hxloli:lyricsShown"), hooks_.lyricsShown());
    const LibraryTrack *t = track();
    if (!t)
        return m;
    m.insert(QStringLiteral("xesam:title"), t->title);
    if (!t->artist.isEmpty())
        m.insert(QStringLiteral("xesam:artist"), QStringList{t->artist});
    // 远程曲目的 "专辑" 是番剧名
    const QString album = t->origin == Origin::Local ? t->album : t->group;
    if (!album.isEmpty())
        m.insert(QStringLiteral("xesam:album"), album);
    const qint64 ms = player_->duration() > 0 ? player_->duration() : t->durationMs;
    if (ms > 0)
        m.insert(QStringLiteral("mpris:length"), qlonglong(ms * 1000));
    // 本地内嵌封面已由曲库写进缓存目录, 这里是 file:// 或 CDN 的 https://
    const QUrl art = lib_->coverUrl(*t);
    if (!art.isEmpty())
        m.insert(QStringLiteral("mpris:artUrl"), QString::fromUtf8(art.toEncoded()));
    return m;
}

qint64 Mpris::positionUs() const {
    return player_->position() * 1000;
}

double Mpris::volume() const {
    return player_->volume();
}

void Mpris::setVolume(double v) {
    player_->setVolume(v);
}

bool Mpris::canGoNext() const {
    return !lib_->tracks().isEmpty();
}

bool Mpris::canPlay() const {
    return !lib_->tracks().isEmpty();
}

bool Mpris::canPause() const {
    return player_->current() >= 0;
}

bool Mpris::canSeek() const {
    return player_->current() >= 0 && player_->duration() > 0;
}

// 会变的属性; Position 按规范不发 PropertiesChanged, 跳转走 Seeked
QVariantMap Mpris::changing() const {
    return {
        {QStringLiteral("PlaybackStatus"), playbackStatus()},
        {QStringLiteral("Metadata"), metadata()},
        {QStringLiteral("Volume"), volume()},
        {QStringLiteral("CanGoNext"), canGoNext()},
        {QStringLiteral("CanGoPrevious"), canGoNext()},
        {QStringLiteral("CanPlay"), canPlay()},
        {QStringLiteral("CanPause"), canPause()},
        {QStringLiteral("CanSeek"), canSeek()},
    };
}

void Mpris::markDirty() {
    if (flushQueued_)
        return;
    flushQueued_ = true;
    QMetaObject::invokeMethod(this, &Mpris::flush, Qt::QueuedConnection);
}

void Mpris::flush() {
    flushQueued_ = false;
    const QVariantMap now = changing();
    QVariantMap diff;
    for (auto it = now.begin(); it != now.end(); ++it)
        if (sent_.value(it.key()) != it.value())
            diff.insert(it.key(), it.value());
    sent_ = now;
    if (diff.isEmpty())
        return;
    QDBusMessage sig = QDBusMessage::createSignal(kObjectPath, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                  QStringLiteral("PropertiesChanged"));
    sig << kPlayerIface << diff << QStringList();
    QDBusConnection::sessionBus().send(sig);
}

void Mpris::onPosition() {
    const qint64 pos = player_->position();
    const qint64 at = clock_.elapsed();
    const qint64 expected = lastPos_ + (lastPlaying_ ? at - lastAt_ : 0);
    if (std::abs(pos - expected) > kSeekJumpMs)
        emit seeked(pos * 1000);
    lastPos_ = pos;
    lastAt_ = at;
    lastPlaying_ = player_->playing();
}

} // namespace hxdl
