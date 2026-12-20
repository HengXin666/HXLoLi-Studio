// 本地歌曲的索引与扫描, 都在扫描线程里跑
#pragma once

#include "library/library.h"

#include <QHash>
#include <optional>

namespace hxdl {

// 索引里的一首歌: track 是上次发布的样子, 其余用来判断文件变没变
struct LocalEntry {
    LibraryTrack track; // audio 为规范路径, addedAt 为文件修改时间
    qint64 size = 0;
    QString tagAlbum; // 标签里的专辑, 可为空
    QString art;      // 内嵌封面在 covers/ 里的副本, 可为空
};

// 同目录的封面图: 没变 (大小与修改时间) 就沿用上次的小封面
struct LocalImage {
    qint64 size = 0;
    qint64 mtime = 0;
    QString thumb;
};

// cacheRoot/local-index.json
struct LocalIndex {
    QStringList dirs;            // 扫的是哪些目录
    QVector<LocalEntry> entries; // 已按 TrackFilter 的默认顺序排好
    QHash<QString, LocalImage> images;
};

struct LocalScan {
    QVector<LibraryTrack> tracks;
    QStringList dirs; // 扫到的每个目录 (含根), 给文件监视用
    int unchanged = 0, parsed = 0, removed = 0;
};

std::optional<LocalIndex> readLocalIndex(const QString &cacheRoot);
void writeLocalIndex(const QString &cacheRoot, const LocalIndex &index);
// 索引是这些目录的, 且引用的封面与小封面都还在时, 直接给出上次的曲目; 否则为空
std::optional<QVector<LibraryTrack>> tracksFromIndex(const LocalIndex &index, const QStringList &dirs);
// 列目录, 只对新文件与变了的文件用 TagLib; 结果有变化时重写索引并清掉没人用的封面与小封面
LocalScan scanMusicDirs(const QStringList &dirs, const QString &cacheRoot, const std::optional<LocalIndex> &old);

} // namespace hxdl
