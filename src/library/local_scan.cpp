// 本地歌曲扫描 (见 library.h scanMusicDirs), 在扫描线程里跑
#include "library/library.h"

#include <QCollator>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <algorithm>
#include <numeric>
#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/tpropertymap.h>
#include <taglib/tvariant.h>
#include <utility>
#include <vector>

namespace hxdl {

namespace {

constexpr int kIndexVersion = 1;
constexpr int kThumb = 96;

const QStringList kAudioExt{QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("m4a"),
                            QStringLiteral("ogg"), QStringLiteral("opus"), QStringLiteral("wav"),
                            QStringLiteral("aac"), QStringLiteral("ape"),  QStringLiteral("wma")};

// local-index.json 里一首歌: 文件没变 (大小与修改时间) 就不再用 TagLib 打开
struct Indexed {
    qint64 size = 0;
    qint64 mtime = 0;
    QString title, artist, album;
    qint64 durationMs = 0;
    bool embedded = false; // 有内嵌封面 (covers/<id>.img)
};

QHash<QString, Indexed> readIndex(const QString &path) {
    QHash<QString, Indexed> out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return out;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    if (root.value(QLatin1String("version")).toInt() != kIndexVersion)
        return out;
    const QJsonObject files = root.value(QLatin1String("files")).toObject();
    for (auto it = files.begin(); it != files.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        out.insert(it.key(),
                   Indexed{qint64(o.value(QLatin1String("size")).toDouble()),
                           qint64(o.value(QLatin1String("mtime")).toDouble()),
                           o.value(QLatin1String("title")).toString(), o.value(QLatin1String("artist")).toString(),
                           o.value(QLatin1String("album")).toString(),
                           qint64(o.value(QLatin1String("duration")).toDouble()),
                           o.value(QLatin1String("embedded")).toBool()});
    }
    return out;
}

void writeIndex(const QString &path, const QHash<QString, Indexed> &index) {
    QJsonObject files;
    for (auto it = index.begin(); it != index.end(); ++it) {
        const Indexed &e = it.value();
        files.insert(it.key(), QJsonObject{{QStringLiteral("size"), double(e.size)},
                                           {QStringLiteral("mtime"), double(e.mtime)},
                                           {QStringLiteral("title"), e.title},
                                           {QStringLiteral("artist"), e.artist},
                                           {QStringLiteral("album"), e.album},
                                           {QStringLiteral("duration"), double(e.durationMs)},
                                           {QStringLiteral("embedded"), e.embedded}});
    }
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(QJsonDocument(QJsonObject{{QStringLiteral("version"), kIndexVersion}, {QStringLiteral("files"), files}})
                .toJson(QJsonDocument::Compact));
    f.commit();
}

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
        QDir().mkpath(dir);
        QSaveFile out(path);
        if (out.open(QIODevice::WriteOnly) && out.write(data.data(), qint64(data.size())) == qint64(data.size()) &&
            out.commit())
            return path;
    }
    return {};
}

// 列表与侧栏用的小封面: 解码时就缩到短边 kThumb, 再居中裁成方形; 按源图路径命名, 同目录共用的 cover.jpg 只做一张;
// 源图比缩略图新时重做
QString thumbnail(const QString &src, const QString &dir, int *made) {
    if (src.isEmpty())
        return {};
    const QString path =
        dir + QLatin1Char('/') +
        QString::fromLatin1(QCryptographicHash::hash(src.toUtf8(), QCryptographicHash::Sha1).toHex().left(16)) +
        QStringLiteral(".jpg");
    const QFileInfo out(path);
    if (out.size() > 0 && out.lastModified() >= QFileInfo(src).lastModified())
        return path;
    QImageReader r(src);
    r.setAutoTransform(true);
    const QSize s = r.size();
    if (s.isValid() && std::min(s.width(), s.height()) > kThumb) {
        const double k = double(kThumb) / std::min(s.width(), s.height());
        r.setScaledSize(QSize(std::max(kThumb, qRound(s.width() * k)), std::max(kThumb, qRound(s.height() * k))));
    }
    QImage img = r.read();
    if (img.isNull())
        return {};
    const int side = std::min(img.width(), img.height());
    img = img.copy((img.width() - side) / 2, (img.height() - side) / 2, side, side);
    if (side > kThumb)
        img = img.scaled(kThumb, kThumb, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QDir().mkpath(dir);
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || !img.convertToFormat(QImage::Format_RGB32).save(&f, "JPEG", 85) || !f.commit())
        return {};
    ++*made;
    return path;
}

QString tagString(const TagLib::String &s) {
    return QString::fromStdWString(s.toWString()).trimmed();
}

} // namespace

QVector<LibraryTrack> scanMusicDirs(const QStringList &dirs, const QString &cacheRoot) {
    QElapsedTimer clock;
    clock.start();
    const QString coverCache = cacheRoot + QStringLiteral("/covers");
    const QString thumbCache = cacheRoot + QStringLiteral("/thumbs");
    const QString indexPath = cacheRoot + QStringLiteral("/local-index.json");
    const QHash<QString, Indexed> old = readIndex(indexPath);
    QHash<QString, Indexed> index;
    QHash<QString, QStringList> dirFiles; // 每个目录只列一次, 找歌词与同名封面
    QHash<QString, QString> thumbOf;      // 源图 -> 小封面
    int reused = 0, read = 0, thumbs = 0;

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
            const QString embeddedPath = coverCache + QLatin1Char('/') + t.id + QStringLiteral(".img");

            Indexed e;
            const auto hit = old.constFind(path);
            if (hit != old.constEnd() && hit->size == fi.size() && hit->mtime == t.addedAt &&
                (!hit->embedded || QFileInfo(embeddedPath).size() > 0)) {
                e = *hit;
                ++reused;
            } else {
                ++read;
                e.size = fi.size();
                e.mtime = t.addedAt;
                const int dash = base.indexOf(QStringLiteral(" - "));
                e.artist = dash > 0 ? base.left(dash).trimmed() : QString();
                e.title = dash > 0 ? base.mid(dash + 3).trimmed() : base;
                // 文件换过: 旧的内嵌封面不能再用
                if (hit != old.constEnd())
                    QFile::remove(embeddedPath);
                TagLib::FileRef f(QFile::encodeName(path).constData(), true, TagLib::AudioProperties::Fast);
                if (!f.isNull()) {
                    if (const TagLib::Tag *tag = f.tag()) {
                        if (const QString v = tagString(tag->title()); !v.isEmpty())
                            e.title = v;
                        if (const QString v = tagString(tag->artist()); !v.isEmpty())
                            e.artist = v;
                        e.album = tagString(tag->album());
                    }
                    if (const TagLib::AudioProperties *ap = f.audioProperties())
                        e.durationMs = ap->lengthInMilliseconds();
                    e.embedded = !embeddedCover(f, coverCache, t.id).isEmpty();
                }
            }
            index.insert(path, e);
            t.title = e.title;
            t.artist = e.artist;
            t.album = e.album.isEmpty() ? t.folder : e.album;
            t.durationMs = e.durationMs;
            t.cover = e.embedded ? embeddedPath : QString();
            t.group = t.folder;

            const QDir dir = fi.dir();
            auto names = dirFiles.find(dir.absolutePath());
            if (names == dirFiles.end())
                names = dirFiles.insert(dir.absolutePath(), dir.entryList(QDir::Files, QDir::Name));
            // 歌词: 名.ass 为默认, 名.<标签>.ass 为其它版本
            const QRegularExpression re(QStringLiteral("^") + QRegularExpression::escape(base) +
                                            QStringLiteral("(?:\\.(.+))?\\.ass$"),
                                        QRegularExpression::CaseInsensitiveOption);
            for (const QString &name : std::as_const(*names)) {
                if (!name.endsWith(QLatin1String(".ass"), Qt::CaseInsensitive))
                    continue;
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
                    if (names->contains(c)) {
                        t.cover = dir.absoluteFilePath(c);
                        break;
                    }
                }
            }
            auto th = thumbOf.find(t.cover);
            if (th == thumbOf.end())
                th = thumbOf.insert(t.cover, thumbnail(t.cover, thumbCache, &thumbs));
            t.thumb = *th;
            out << t;
        }
    }
    if (read > 0 || index.size() != old.size())
        writeIndex(indexPath, index);

    // 同 TrackFilter 的默认顺序: 按分组 (文件夹) 再按歌名
    QCollator coll;
    std::vector<std::pair<QCollatorSortKey, QCollatorSortKey>> keys;
    keys.reserve(out.size());
    for (const LibraryTrack &t : std::as_const(out))
        keys.emplace_back(coll.sortKey(t.group), coll.sortKey(t.title));
    QList<int> order(out.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        if (const int c = keys[a].first.compare(keys[b].first))
            return c < 0;
        return keys[a].second.compare(keys[b].second) < 0;
    });
    QVector<LibraryTrack> sorted;
    sorted.reserve(out.size());
    for (int i : std::as_const(order))
        sorted << std::move(out[i]);
    qInfo("[library] local scan: %lld files, %d reused from index, %d read with TagLib, %d thumbnails made, %lld ms",
          qlonglong(sorted.size()), reused, read, thumbs, qlonglong(clock.elapsed()));
    return sorted;
}

} // namespace hxdl
