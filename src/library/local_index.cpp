// local-index.json 的读写, 以及只凭索引拼出上次的本地曲目
#include "library/local_scan.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>

namespace hxdl {

namespace {

// 改了索引里存的东西就加一, 旧索引整份重建
constexpr int kIndexVersion = 2;

QString indexPath(const QString &cacheRoot) {
    return cacheRoot + QStringLiteral("/local-index.json");
}

QString str(const QJsonObject &o, const char *k) {
    return o.value(QLatin1String(k)).toString();
}

qint64 num(const QJsonObject &o, const char *k) {
    return qint64(o.value(QLatin1String(k)).toDouble());
}

LyricRef localLyric(const QString &label, const QString &path) {
    return LyricRef{label.isEmpty() ? QStringLiteral("default") : label,
                    label.isEmpty() ? QStringLiteral("歌词") : label, path, QString()};
}

} // namespace

std::optional<LocalIndex> readLocalIndex(const QString &cacheRoot) {
    QFile f(indexPath(cacheRoot));
    if (!f.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    if (root.value(QLatin1String("version")).toInt() != kIndexVersion)
        return std::nullopt;
    LocalIndex index;
    for (const QJsonValue &d : root.value(QLatin1String("dirs")).toArray())
        index.dirs << d.toString();
    const QJsonArray tracks = root.value(QLatin1String("tracks")).toArray();
    index.entries.reserve(tracks.size());
    for (const QJsonValue &v : tracks) {
        const QJsonObject o = v.toObject();
        LocalEntry e;
        LibraryTrack &t = e.track;
        t.origin = Origin::Local;
        t.id = str(o, "id");
        t.audio = str(o, "path");
        t.title = str(o, "title");
        t.artist = str(o, "artist");
        t.folder = str(o, "folder");
        t.group = t.folder;
        e.tagAlbum = str(o, "album");
        t.album = e.tagAlbum.isEmpty() ? t.folder : e.tagAlbum;
        t.durationMs = num(o, "duration");
        t.addedAt = num(o, "mtime");
        t.cover = str(o, "cover");
        t.thumb = str(o, "thumb");
        for (const QJsonValue &lv : o.value(QLatin1String("lyrics")).toArray()) {
            const QJsonObject l = lv.toObject();
            t.lyrics << localLyric(str(l, "label"), str(l, "path"));
        }
        e.size = num(o, "size");
        e.art = str(o, "art");
        if (t.id.isEmpty() || t.audio.isEmpty())
            return std::nullopt;
        index.entries << e;
    }
    const QJsonObject images = root.value(QLatin1String("images")).toObject();
    for (auto it = images.begin(); it != images.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        index.images.insert(it.key(), LocalImage{num(o, "size"), num(o, "mtime"), str(o, "thumb")});
    }
    return index;
}

void writeLocalIndex(const QString &cacheRoot, const LocalIndex &index) {
    QJsonArray tracks;
    for (const LocalEntry &e : index.entries) {
        const LibraryTrack &t = e.track;
        QJsonArray lyrics;
        for (const LyricRef &r : t.lyrics)
            lyrics.append(QJsonObject{
                {QStringLiteral("label"),
                 r.key == QLatin1String("default") && r.label == QStringLiteral("歌词") ? QString() : r.label},
                {QStringLiteral("path"), r.assPath}});
        tracks.append(QJsonObject{{QStringLiteral("id"), t.id},
                                  {QStringLiteral("path"), t.audio},
                                  {QStringLiteral("size"), double(e.size)},
                                  {QStringLiteral("mtime"), double(t.addedAt)},
                                  {QStringLiteral("title"), t.title},
                                  {QStringLiteral("artist"), t.artist},
                                  {QStringLiteral("album"), e.tagAlbum},
                                  {QStringLiteral("folder"), t.folder},
                                  {QStringLiteral("duration"), double(t.durationMs)},
                                  {QStringLiteral("art"), e.art},
                                  {QStringLiteral("cover"), t.cover},
                                  {QStringLiteral("thumb"), t.thumb},
                                  {QStringLiteral("lyrics"), lyrics}});
    }
    QJsonObject images;
    for (auto it = index.images.begin(); it != index.images.end(); ++it)
        images.insert(it.key(), QJsonObject{{QStringLiteral("size"), double(it->size)},
                                            {QStringLiteral("mtime"), double(it->mtime)},
                                            {QStringLiteral("thumb"), it->thumb}});
    const QJsonObject root{{QStringLiteral("version"), kIndexVersion},
                           {QStringLiteral("dirs"), QJsonArray::fromStringList(index.dirs)},
                           {QStringLiteral("tracks"), tracks},
                           {QStringLiteral("images"), images}};
    QSaveFile f(indexPath(cacheRoot));
    if (f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(root).toJson(QJsonDocument::Compact)) > 0)
        f.commit();
}

std::optional<QVector<LibraryTrack>> tracksFromIndex(const LocalIndex &index, const QStringList &dirs) {
    if (index.dirs != dirs)
        return std::nullopt;
    // 缓存页清过封面时小封面已不在: 这时不发布, 等扫描重做
    QSet<QString> checked;
    QVector<LibraryTrack> out;
    out.reserve(index.entries.size());
    for (const LocalEntry &e : index.entries) {
        for (const QString &p : {e.art, e.track.thumb}) {
            if (p.isEmpty() || checked.contains(p))
                continue;
            if (QFileInfo(p).size() <= 0)
                return std::nullopt;
            checked.insert(p);
        }
        out << e.track;
    }
    return out;
}

} // namespace hxdl
