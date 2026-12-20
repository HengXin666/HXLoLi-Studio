#include "library/library.h"

#include "assets/fetcher.h"
#include "library/local_scan.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QThread>
#include <QTimer>
#include <algorithm>

namespace hxdl {

namespace {

// 博客主线上记录的音乐库 tag, 与 data/musicCdnVersion.ts 同一个
const QString kTagUrl =
    QStringLiteral("https://raw.githubusercontent.com/HengXin666/HXLoLi/main/data/musicCdnVersion.ts");
const QString kCfOrigin = QStringLiteral("https://hxloli-music.woa.qzz.io");
const QString kJsdelivr = QStringLiteral("https://cdn.jsdelivr.net/gh/HengXin666/HXLoLi-Music@");

proto::Cdn cdnFor(const QString &tag) {
    proto::Cdn c;
    if (tag.isEmpty())
        return c;
    c.origin = kCfOrigin;
    c.query = QStringLiteral("?v=") + QString::fromLatin1(QUrl::toPercentEncoding(tag));
    c.jsdelivr = kJsdelivr + tag;
    return c;
}

bool writeAtomic(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit();
}

QByteArray readAll(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QString str(const QJsonObject &o, const char *k) {
    return o.value(QLatin1String(k)).toString();
}

} // namespace

Library::Library(QString cacheRoot, QStringList repoRoots, QStringList musicDirs, QObject *parent)
    : QObject(parent), cacheRoot_(std::move(cacheRoot)), repoRoots_(std::move(repoRoots)),
      musicDirs_(std::move(musicDirs)), nam_(new QNetworkAccessManager(this)) {
    remote_.tag = QString::fromUtf8(readAll(cacheRoot_ + QStringLiteral("/remote-tag.txt"))).trimmed();
    remote_.cdn = cdnFor(remote_.tag);
}

void Library::refresh(bool rescanLocal) {
    resolveTag();
    localWanted_ = localWanted_ || rescanLocal;
    if (localWanted_)
        scanLocal();
}

void Library::loadLocal() {
    if (localWanted_)
        return;
    localWanted_ = true;
    scanLocal();
}

void Library::setMusicDirs(const QStringList &dirs) {
    musicDirs_ = dirs;
    localWanted_ = true;
    scanLocal();
}

int Library::indexOf(const QString &id) const {
    for (int i = 0; i < tracks_.size(); ++i)
        if (tracks_[i].id == id)
            return i;
    return -1;
}

QString Library::repoFile(const QString &rel) const {
    for (const QString &root : repoRoots_) {
        const QString p = root + rel;
        if (QFileInfo(p).isFile())
            return p;
    }
    return {};
}

QUrl Library::remoteUrl(const QString &rel) const {
    if (remote_.cdn.origin.isEmpty())
        return {};
    QUrl u(remote_.cdn.origin);
    u.setPath(rel, QUrl::DecodedMode);
    u.setQuery(remote_.cdn.query.mid(1));
    return u;
}

QUrl Library::jsdelivrUrl(const QString &rel) const {
    if (remote_.cdn.jsdelivr.isEmpty())
        return {};
    QUrl u(remote_.cdn.jsdelivr);
    u.setPath(u.path() + rel, QUrl::DecodedMode);
    return u;
}

QUrl Library::thumbUrl(const LibraryTrack &t) const {
    return t.thumb.isEmpty() ? coverUrl(t) : QUrl::fromLocalFile(t.thumb);
}

QUrl Library::coverUrl(const LibraryTrack &t) const {
    if (t.cover.isEmpty())
        return {};
    if (t.origin == Origin::Local)
        return QUrl::fromLocalFile(t.cover);
    const QString local = repoFile(t.cover);
    return local.isEmpty() ? remoteUrl(t.cover) : QUrl::fromLocalFile(local);
}

void Library::resolveTag() {
    QNetworkRequest req{QUrl(kTagUrl)};
    req.setTransferTimeout(8000);
    QNetworkReply *reply = nam_->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const auto m = QRegularExpression(QStringLiteral("MUSIC_CDN_TAG\\s*=\\s*'([^']+)'"))
                           .match(QString::fromUtf8(reply->readAll()));
        if (reply->error() == QNetworkReply::NoError && m.hasMatch()) {
            const QString tag = m.captured(1);
            if (tag != remote_.tag) {
                qInfo("[library] music tag %s -> %s", qPrintable(remote_.tag), qPrintable(tag));
                remote_.tag = tag;
                remote_.cdn = cdnFor(tag);
                writeAtomic(cacheRoot_ + QStringLiteral("/remote-tag.txt"), tag.toUtf8());
            }
        } else {
            qWarning("[library] tag lookup failed (%s), using %s", qPrintable(reply->errorString()),
                     remote_.tag.isEmpty() ? "local repo" : qPrintable(remote_.tag));
        }
        loadPlaylist();
    });
}

void Library::loadPlaylist() {
    const QString tagDir = remote_.tag.isEmpty() ? QStringLiteral("untagged") : remote_.tag;
    const QString dir = cacheRoot_ + QStringLiteral("/playlist");
    const QString cached = dir + QLatin1Char('/') + tagDir + QStringLiteral(".json");
    auto use = [this](const QByteArray &body, const QString &from) {
        remoteTracks_ = parsePlaylist(body);
        qInfo("[library] playlist: %lld tracks (%s)", qlonglong(remoteTracks_.size()), qPrintable(from));
        publish();
    };
    if (QFileInfo::exists(cached)) {
        use(readAll(cached), QStringLiteral("cache"));
        return;
    }
    emit status(QStringLiteral("正在取博客曲库"));
    auto *fetcher = new Fetcher(nam_, remote_.cdn, repoRoots_, this);
    fetcher->get(QStringLiteral("/playlist.json"), true, [this, fetcher, dir, cached, use](const FetchResult &r) {
        fetcher->deleteLater();
        if (r.ok() && QJsonDocument::fromJson(r.body).isArray()) {
            // 只留当前 tag 的一份
            if (r.source != QLatin1String("local") && writeAtomic(cached, r.body))
                for (const QFileInfo &old : QDir(dir).entryInfoList({QStringLiteral("*.json")}, QDir::Files))
                    if (old.absoluteFilePath() != QFileInfo(cached).absoluteFilePath())
                        QFile::remove(old.absoluteFilePath());
            use(r.body, r.source);
            return;
        }
        // 网络与本机仓库都不行: 用旧 tag 的那份
        for (const QFileInfo &f : QDir(dir).entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Time)) {
            const QByteArray old = readAll(f.absoluteFilePath());
            if (QJsonDocument::fromJson(old).isArray()) {
                use(old, QStringLiteral("stale ") + f.completeBaseName());
                return;
            }
        }
        emit status(QStringLiteral("博客曲库取不到: ") + (r.error.isEmpty() ? QString::number(r.status) : r.error));
    });
}

QVector<LibraryTrack> Library::parsePlaylist(const QByteArray &json) const {
    QVector<LibraryTrack> out;
    for (const QJsonValue &v : QJsonDocument::fromJson(json).array()) {
        const QJsonObject o = v.toObject();
        LibraryTrack t;
        t.id = str(o, "id");
        t.title = str(o, "title");
        t.artist = str(o, "artist");
        t.audio = str(o, "audioUrl");
        t.audioWeb = str(o, "audioWebUrl");
        t.cover = str(o, "coverUrl");
        const QJsonObject anime = o.value(QLatin1String("anime")).toObject();
        t.group = anime.isEmpty() ? QStringLiteral("其它") : str(anime, "title");
        // 同 musicDataLoader.ts normalizeLyrics: 新格式 lyrics[], 旧格式只有 assUrl
        for (const QJsonValue &lv : o.value(QLatin1String("lyrics")).toArray()) {
            const QJsonObject l = lv.toObject();
            LyricRef r{str(l, "key"), str(l, "label"), str(l, "assUrl"), str(l, "detailId")};
            if (r.assPath.isEmpty() ||
                std::any_of(t.lyrics.begin(), t.lyrics.end(), [&](const LyricRef &x) { return x.key == r.key; }))
                continue;
            if (r.key.isEmpty())
                r.key = QStringLiteral("l%1").arg(t.lyrics.size());
            if (r.label.isEmpty())
                r.label = r.key;
            t.lyrics << r;
        }
        if (t.lyrics.isEmpty() && !str(o, "assUrl").isEmpty())
            t.lyrics << LyricRef{QStringLiteral("default"), QStringLiteral("歌词"), str(o, "assUrl"), QString()};
        for (LyricRef &r : t.lyrics)
            if (r.detailId.isEmpty())
                r.detailId = t.id;
        if (!t.id.isEmpty() && !t.audio.isEmpty())
            out << t;
    }
    return out;
}

void Library::scanLocal(bool quiet) {
    const quint64 token = ++scanToken_;
    const bool fromIndex = !localPublished_;
    if (!quiet) {
        scanning_ = true;
        emit status(QStringLiteral("正在扫描本地歌曲"));
    }
    const QStringList dirs = musicDirs_;
    QPointer<Library> self(this);
    const QString root = cacheRoot_;
    auto post = [self, token](QVector<LibraryTrack> found, bool verified, QStringList seenDirs) {
        QMetaObject::invokeMethod(
            qApp,
            [self, token, found = std::move(found), verified, seenDirs = std::move(seenDirs)] {
                if (!self || token != self->scanToken_)
                    return;
                self->applyLocal(found, verified);
                if (verified)
                    self->watch(seenDirs);
            },
            Qt::QueuedConnection);
    };
    QThread *th = QThread::create([dirs, root, fromIndex, post] {
        const std::optional<LocalIndex> index = readLocalIndex(root);
        // 第一次: 先照索引上屏, 不列目录也不开文件, 再核对
        if (fromIndex && index) {
            QElapsedTimer clock;
            clock.start();
            if (std::optional<QVector<LibraryTrack>> found = tracksFromIndex(*index, dirs)) {
                qInfo("[library] local from index: %lld tracks, %lld ms", qlonglong(found->size()),
                      qlonglong(clock.elapsed()));
                post(std::move(*found), false, {});
            }
        }
        LocalScan scan = scanMusicDirs(dirs, root, index);
        post(std::move(scan.tracks), true, std::move(scan.dirs));
    });
    connect(th, &QThread::finished, th, &QObject::deleteLater);
    th->start(QThread::LowPriority);
}

void Library::applyLocal(QVector<LibraryTrack> found, bool verified) {
    const bool wasScanning = scanning_;
    if (verified || !localPublished_)
        scanning_ = false;
    if (!localPublished_) {
        // 第一次: 接在后面, 列表的滚动位置与已建的行都不动
        localTracks_ = std::move(found);
        localPublished_ = true;
        const int first = int(tracks_.size());
        tracks_ += localTracks_;
        if (tracks_.size() > first)
            emit appended(first);
        emit status(QString());
        return;
    }
    if (found == localTracks_) {
        if (wasScanning)
            emit status(QString());
        return;
    }
    qInfo("[library] local: %lld tracks (replaced)", qlonglong(found.size()));
    localTracks_ = std::move(found);
    publish();
}

// 监视每个扫到的目录: 增删改名时文件夹会变, 等它安静 1.5 s 再在后台核对一次
void Library::watch(const QStringList &dirs) {
    if (!watcher_) {
        watcher_ = new QFileSystemWatcher(this);
        settle_ = new QTimer(this);
        settle_->setSingleShot(true);
        settle_->setInterval(1500);
        connect(watcher_, &QFileSystemWatcher::directoryChanged, settle_, qOverload<>(&QTimer::start));
        connect(settle_, &QTimer::timeout, this, [this] { scanLocal(true); });
    }
    const QStringList now = watcher_->directories();
    const QSet<QString> want(dirs.begin(), dirs.end());
    QStringList gone;
    for (const QString &d : now)
        if (!want.contains(d))
            gone << d;
    if (!gone.isEmpty())
        watcher_->removePaths(gone);
    QStringList added;
    const QSet<QString> have(now.begin(), now.end());
    for (const QString &d : want)
        if (!have.contains(d))
            added << d;
    if (!added.isEmpty())
        watcher_->addPaths(added);
}

void Library::publish() {
    tracks_ = remoteTracks_;
    if (localPublished_)
        tracks_ += localTracks_;
    emit changed();
    emit status(scanning_ ? QStringLiteral("正在扫描本地歌曲") : QString());
}

} // namespace hxdl
