// 本地歌曲扫描 (见 local_scan.h scanMusicDirs), 在扫描线程里跑
#include "library/local_scan.h"

#include <QBuffer>
#include <QCollator>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QMutex>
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

// 小封面边长: 同 Cover.qml 列表行的 sourceSize (size 40 的两倍), 解码时不用再缩放
constexpr int kThumb = 80;

const QStringList kAudioExt{QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("m4a"),
                            QStringLiteral("ogg"), QStringLiteral("opus"), QStringLiteral("wav"),
                            QStringLiteral("aac"), QStringLiteral("ape"),  QStringLiteral("wma")};

QString contentHash(const QByteArray &data) {
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha1).toHex().left(16));
}

bool saveAtomic(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit();
}

// 封面与小封面所在的缓存目录, 以及这一轮已确认存在的文件
struct ArtCache {
    QString covers, thumbs;
    QHash<QString, bool> present;
    int made = 0;

    bool exists(const QString &p) {
        if (p.isEmpty())
            return false;
        auto it = present.find(p);
        if (it == present.end())
            it = present.insert(p, QFileInfo(p).size() > 0);
        return *it;
    }

    // 小封面按图的内容命名: 同一张图 (同一张专辑) 只有一个文件, 列表里也只解码一次;
    // 解码时就缩到短边 kThumb, 再居中裁成方形
    QString thumb(const QByteArray &data) {
        const QString path = thumbs + QLatin1Char('/') + contentHash(data) + QStringLiteral("-%1.jpg").arg(kThumb);
        if (exists(path))
            return path;
        QBuffer buf;
        buf.setData(data);
        buf.open(QIODevice::ReadOnly);
        QImageReader r(&buf);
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
        if (side != kThumb)
            img = img.scaled(kThumb, kThumb, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        QByteArray jpeg;
        QBuffer out(&jpeg);
        out.open(QIODevice::WriteOnly);
        if (!img.convertToFormat(QImage::Format_RGB32).save(&out, "JPEG", 85) || !saveAtomic(path, jpeg))
            return {};
        present.insert(path, true);
        ++made;
        return path;
    }

    // 内嵌封面按内容存一份, 同一张图的歌共用
    QString art(const QByteArray &data) {
        const QString path = covers + QLatin1Char('/') + contentHash(data) + QStringLiteral(".img");
        if (exists(path))
            return path;
        if (!saveAtomic(path, data))
            return {};
        present.insert(path, true);
        return path;
    }
};

QByteArray pictureOf(TagLib::FileRef &f) {
    const auto pics = f.complexProperties("PICTURE");
    for (const auto &pic : pics) {
        const auto it = pic.find("data");
        if (it == pic.end())
            continue;
        const TagLib::ByteVector data = it->second.toByteVector();
        if (!data.isEmpty())
            return QByteArray(data.data(), qsizetype(data.size()));
    }
    return {};
}

QString tagString(const TagLib::String &s) {
    return QString::fromStdWString(s.toWString()).trimmed();
}

// 新文件或变了的文件: 用 TagLib 读标签, 时长与内嵌封面; 没有标签时按 "歌手 - 歌名" 拆文件名
void parse(LocalEntry &e, const QString &base, ArtCache &cache) {
    LibraryTrack &t = e.track;
    const int dash = base.indexOf(QStringLiteral(" - "));
    t.artist = dash > 0 ? base.left(dash).trimmed() : QString();
    t.title = dash > 0 ? base.mid(dash + 3).trimmed() : base;
    TagLib::FileRef f(QFile::encodeName(t.audio).constData(), true, TagLib::AudioProperties::Fast);
    if (f.isNull())
        return;
    if (const TagLib::Tag *tag = f.tag()) {
        if (const QString v = tagString(tag->title()); !v.isEmpty())
            t.title = v;
        if (const QString v = tagString(tag->artist()); !v.isEmpty())
            t.artist = v;
        e.tagAlbum = tagString(tag->album());
    }
    if (const TagLib::AudioProperties *ap = f.audioProperties())
        t.durationMs = ap->lengthInMilliseconds();
    if (const QByteArray pic = pictureOf(f); !pic.isEmpty()) {
        e.art = cache.art(pic);
        t.thumb = e.art.isEmpty() ? QString() : cache.thumb(pic);
    }
}

// 歌词 (名.ass 为默认, 名.<标签>.ass 为其它版本) 与没有内嵌封面时的同目录图片
void sidecars(LibraryTrack &t, const QString &base, const QDir &dir, const QStringList &names) {
    const QRegularExpression re(QStringLiteral("^") + QRegularExpression::escape(base) +
                                    QStringLiteral("(?:\\.(.+))?\\.ass$"),
                                QRegularExpression::CaseInsensitiveOption);
    for (const QString &name : names) {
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
    if (!t.cover.isEmpty())
        return;
    for (const QString &c : {base + QStringLiteral(".jpg"), base + QStringLiteral(".png"),
                             base + QStringLiteral(".webp"), QStringLiteral("cover.jpg"), QStringLiteral("cover.png"),
                             QStringLiteral("folder.jpg"), QStringLiteral("folder.png")}) {
        if (names.contains(c)) {
            t.cover = dir.absoluteFilePath(c);
            return;
        }
    }
}

// 同 TrackFilter 的默认顺序: 按分组 (文件夹) 再按歌名
void sortDefault(QVector<LocalEntry> &entries) {
    QCollator coll;
    std::vector<std::pair<QCollatorSortKey, QCollatorSortKey>> keys;
    keys.reserve(entries.size());
    for (const LocalEntry &e : std::as_const(entries))
        keys.emplace_back(coll.sortKey(e.track.group), coll.sortKey(e.track.title));
    QList<int> order(entries.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        if (const int c = keys[a].first.compare(keys[b].first))
            return c < 0;
        return keys[a].second.compare(keys[b].second) < 0;
    });
    QVector<LocalEntry> sorted;
    sorted.reserve(entries.size());
    for (int i : std::as_const(order))
        sorted << std::move(entries[i]);
    entries = std::move(sorted);
}

// 删掉索引不再引用的封面与小封面 (换过的图, 删掉的歌)
void dropUnused(const QString &dir, const QSet<QString> &used) {
    for (const QFileInfo &f : QDir(dir).entryInfoList(QDir::Files))
        if (!used.contains(f.absoluteFilePath()))
            QFile::remove(f.absoluteFilePath());
}

} // namespace

LocalScan scanMusicDirs(const QStringList &dirs, const QString &cacheRoot, const std::optional<LocalIndex> &old) {
    // 封面按内容共用, 两轮同时跑会互相清掉对方刚写的文件
    static QMutex one;
    QMutexLocker lock(&one);
    QElapsedTimer clock;
    clock.start();
    ArtCache cache{cacheRoot + QStringLiteral("/covers"), cacheRoot + QStringLiteral("/thumbs"), {}, 0};
    QHash<QString, const LocalEntry *> prev;
    if (old)
        for (const LocalEntry &e : old->entries)
            prev.insert(e.track.audio, &e);

    LocalIndex index;
    index.dirs = dirs;
    LocalScan res;
    QHash<QString, QStringList> dirFiles; // 每个目录只列一次, 找歌词与同名封面
    QSet<QString> seen;
    int imagesRead = 0;
    for (const QString &root : dirs) {
        if (QFileInfo(root).isDir())
            res.dirs << QDir(root).absolutePath();
        QDirIterator it(root, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
        while (it.hasNext()) {
            const QFileInfo fi = it.nextFileInfo();
            if (fi.isDir()) {
                res.dirs << fi.absoluteFilePath();
                continue;
            }
            if (!kAudioExt.contains(fi.suffix().toLower()))
                continue;
            const QString path = fi.canonicalFilePath();
            if (seen.contains(path))
                continue;
            seen.insert(path);
            LocalEntry e;
            LibraryTrack &t = e.track;
            t.origin = Origin::Local;
            t.audio = path;
            t.folder = fi.dir().dirName();
            t.group = t.folder;
            t.addedAt = fi.lastModified().toMSecsSinceEpoch();
            e.size = fi.size();
            const QString base = fi.completeBaseName();

            const LocalEntry *hit = prev.value(path);
            if (hit && hit->size == e.size && hit->track.addedAt == t.addedAt &&
                (hit->art.isEmpty() ||
                 (cache.exists(hit->art) && (hit->track.thumb.isEmpty() || cache.exists(hit->track.thumb))))) {
                t.id = hit->track.id;
                t.title = hit->track.title;
                t.artist = hit->track.artist;
                t.durationMs = hit->track.durationMs;
                e.tagAlbum = hit->tagAlbum;
                e.art = hit->art;
                if (!e.art.isEmpty())
                    t.thumb = hit->track.thumb;
                ++res.unchanged;
            } else {
                t.id = QStringLiteral("local-") +
                       QString::fromLatin1(
                           QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex().left(12));
                parse(e, base, cache);
                ++res.parsed;
            }
            t.album = e.tagAlbum.isEmpty() ? t.folder : e.tagAlbum;
            t.cover = e.art;

            const QDir dir = fi.dir();
            auto names = dirFiles.find(dir.absolutePath());
            if (names == dirFiles.end())
                names = dirFiles.insert(dir.absolutePath(), dir.entryList(QDir::Files, QDir::Name));
            sidecars(t, base, dir, *names);
            if (e.art.isEmpty() && !t.cover.isEmpty()) {
                // 同目录图片: 每张只看一次, 没变就用上次的小封面
                auto img = index.images.find(t.cover);
                if (img == index.images.end()) {
                    const QFileInfo ci(t.cover);
                    LocalImage li{ci.size(), ci.lastModified().toMSecsSinceEpoch(), QString()};
                    const LocalImage was = old ? old->images.value(t.cover) : LocalImage{};
                    if (was.size == li.size && was.mtime == li.mtime && cache.exists(was.thumb)) {
                        li.thumb = was.thumb;
                    } else {
                        QFile f(t.cover);
                        li.thumb = f.open(QIODevice::ReadOnly) ? cache.thumb(f.readAll()) : QString();
                        ++imagesRead;
                    }
                    img = index.images.insert(t.cover, li);
                }
                t.thumb = img->thumb;
            }
            index.entries << std::move(e);
        }
    }
    for (auto it = prev.keyBegin(); it != prev.keyEnd(); ++it)
        res.removed += seen.contains(*it) ? 0 : 1;
    sortDefault(index.entries);
    res.tracks.reserve(index.entries.size());
    for (const LocalEntry &e : std::as_const(index.entries))
        res.tracks << e.track;

    bool same = old && old->dirs == dirs && old->entries.size() == index.entries.size() && imagesRead == 0;
    for (qsizetype i = 0; same && i < index.entries.size(); ++i)
        same = old->entries[i].track == index.entries[i].track && old->entries[i].size == index.entries[i].size;
    if (!same) {
        writeLocalIndex(cacheRoot, index);
        QSet<QString> used;
        for (const LocalEntry &e : std::as_const(index.entries))
            used << e.art << e.track.thumb;
        for (const LocalImage &li : std::as_const(index.images))
            used << li.thumb;
        dropUnused(cache.covers, used);
        dropUnused(cache.thumbs, used);
    }
    qInfo("[library] local verify: %d unchanged, %d parsed, %d removed, %lld ms (%lld tracks, %d thumbnails made)",
          res.unchanged, res.parsed, res.removed, qlonglong(clock.elapsed()), qlonglong(res.tracks.size()), cache.made);
    return res;
}

} // namespace hxdl
