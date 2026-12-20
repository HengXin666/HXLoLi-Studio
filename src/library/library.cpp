#include "library/library.h"

#include "assets/fetcher.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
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
#include <algorithm>
#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/tpropertymap.h>
#include <taglib/tvariant.h>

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

const QStringList kAudioExt{QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("m4a"),
                            QStringLiteral("ogg"), QStringLiteral("opus"), QStringLiteral("wav"),
                            QStringLiteral("aac"), QStringLiteral("ape"),  QStringLiteral("wma")};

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

void Library::scanLocal() {
    const quint64 token = ++scanToken_;
    scanning_ = true;
    emit status(QStringLiteral("正在扫描本地歌曲"));
    const QStringList dirs = musicDirs_;
    QPointer<Library> self(this);
    const QString covers = cacheRoot_ + QStringLiteral("/covers");
    QThread *th = QThread::create([self, token, dirs, covers] {
        QVector<LibraryTrack> found = scanMusicDirs(dirs, covers);
        QMetaObject::invokeMethod(
            qApp,
            [self, token, found = std::move(found)] {
                if (!self || token != self->scanToken_)
                    return;
                self->localTracks_ = found;
                self->scanning_ = false;
                qInfo("[library] local: %lld tracks", qlonglong(found.size()));
                if (self->localPublished_) {
                    self->publish();
                    return;
                }
                // 第一次: 接在后面, 列表的滚动位置与已建的行都不动
                self->localPublished_ = true;
                const int first = int(self->tracks_.size());
                self->tracks_ += self->localTracks_;
                if (self->tracks_.size() > first)
                    emit self->appended(first);
                emit self->status(QString());
            },
            Qt::QueuedConnection);
    });
    connect(th, &QThread::finished, th, &QObject::deleteLater);
    th->start(QThread::LowPriority);
}

void Library::publish() {
    tracks_ = remoteTracks_;
    if (localPublished_)
        tracks_ += localTracks_;
    emit changed();
    emit status(scanning_ ? QStringLiteral("正在扫描本地歌曲") : QString());
}

namespace {

// 内嵌封面写进缓存 (按曲目 id), 已有就不再写
QString embeddedCover(TagLib::FileRef &f, const QString &dir, const QString &id) {
    const QString path = dir + QLatin1Char('/') + id + QStringLiteral(".img");
    if (QFileInfo(path).size() > 0)
        return path;
    const auto pics = f.complexProperties("PICTURE");
    for (const auto &pic : pics) {
        const auto it = pic.find("data");
        if (it == pic.end())
            continue;
        const TagLib::ByteVector data = it->second.toByteVector();
        if (data.isEmpty())
            continue;
        if (writeAtomic(path, QByteArray(data.data(), qsizetype(data.size()))))
            return path;
    }
    return {};
}

QString tagString(const TagLib::String &s) {
    return QString::fromStdWString(s.toWString()).trimmed();
}

} // namespace

QVector<LibraryTrack> scanMusicDirs(const QStringList &dirs, const QString &coverCache) {
    QVector<LibraryTrack> out;
    QSet<QString> seen;
    for (const QString &root : dirs) {
        QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
        while (it.hasNext()) {
            const QFileInfo fi(it.next());
            if (!kAudioExt.contains(fi.suffix().toLower()))
                continue;
            const QString path = fi.canonicalFilePath();
            if (seen.contains(path))
                continue;
            seen.insert(path);
            LibraryTrack t;
            t.origin = Origin::Local;
            t.id =
                QStringLiteral("local-") +
                QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex().left(12));
            t.audio = path;
            t.folder = fi.dir().dirName();
            t.addedAt = fi.lastModified().toMSecsSinceEpoch();
            const QString base = fi.completeBaseName();
            const int dash = base.indexOf(QStringLiteral(" - "));
            t.artist = dash > 0 ? base.left(dash).trimmed() : QString();
            t.title = dash > 0 ? base.mid(dash + 3).trimmed() : base;

            TagLib::FileRef f(QFile::encodeName(path).constData(), true, TagLib::AudioProperties::Fast);
            if (!f.isNull()) {
                if (const TagLib::Tag *tag = f.tag()) {
                    if (const QString v = tagString(tag->title()); !v.isEmpty())
                        t.title = v;
                    if (const QString v = tagString(tag->artist()); !v.isEmpty())
                        t.artist = v;
                    t.album = tagString(tag->album());
                }
                if (const TagLib::AudioProperties *ap = f.audioProperties())
                    t.durationMs = ap->lengthInMilliseconds();
                t.cover = embeddedCover(f, coverCache, t.id);
            }
            if (t.album.isEmpty())
                t.album = t.folder;
            t.group = t.folder;
            const QDir dir = fi.dir();
            // 歌词: 名.ass 为默认, 名.<标签>.ass 为其它版本
            const QString esc = QRegularExpression::escape(base);
            const QRegularExpression re(QStringLiteral("^") + esc + QStringLiteral("(?:\\.(.+))?\\.ass$"),
                                        QRegularExpression::CaseInsensitiveOption);
            for (const QString &name : dir.entryList({QStringLiteral("*.ass")}, QDir::Files, QDir::Name)) {
                const auto m = re.match(name);
                if (!m.hasMatch())
                    continue;
                const QString label = m.captured(1);
                LyricRef r{label.isEmpty() ? QStringLiteral("default") : label,
                           label.isEmpty() ? QStringLiteral("歌词") : label, dir.absoluteFilePath(name), QString()};
                if (label.isEmpty())
                    t.lyrics.prepend(r);
                else
                    t.lyrics << r;
            }
            if (t.cover.isEmpty()) {
                for (const QString &c :
                     {base + QStringLiteral(".jpg"), base + QStringLiteral(".png"), base + QStringLiteral(".webp"),
                      QStringLiteral("cover.jpg"), QStringLiteral("cover.png"), QStringLiteral("folder.jpg"),
                      QStringLiteral("folder.png")}) {
                    if (dir.exists(c)) {
                        t.cover = dir.absoluteFilePath(c);
                        break;
                    }
                }
            }
            out << t;
        }
    }
    std::sort(out.begin(), out.end(), [](const LibraryTrack &a, const LibraryTrack &b) {
        return a.group == b.group ? a.title.localeAwareCompare(b.title) < 0 : a.group.localeAwareCompare(b.group) < 0;
    });
    return out;
}

} // namespace hxdl
