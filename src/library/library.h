// 曲库: 博客音乐库的 playlist.json (远程) 加本机目录里的歌 (本地). 只读快照; 本地歌要用到时才载入,
// 先照上次的索引接在远程后面 (appended), 再在后台核对目录, 有出入时整体替换 (changed)
#pragma once

#include "bridge/protocol.h"

#include <QObject>
#include <QUrl>
#include <QVector>

class QFileSystemWatcher;
class QNetworkAccessManager;
class QTimer;

namespace hxdl {

enum class Origin { Remote, Local };

// 一份歌词; assPath 远程为音乐库相对路径 "/static/...", 本地为绝对路径
struct LyricRef {
    QString key;
    QString label;
    QString assPath;
    QString detailId; // 远程: static/info/<detailId>.json
    bool operator==(const LyricRef &) const = default;
};

struct LibraryTrack {
    QString id;
    QString title;
    QString artist;
    QString group;         // 远程: 番剧名, 本地: 所在目录名
    QString album;         // 本地: 标签里的专辑 (没有时为目录名)
    QString folder;        // 本地: 所在目录名
    qint64 durationMs = 0; // 本地: 标签读出的时长; 远程未知为 0
    qint64 addedAt = 0;    // 本地: 文件修改时间 (毫秒), 用于 "最近添加" 排序
    Origin origin = Origin::Remote;
    QString audio;    // 远程: 相对路径; 本地: 绝对路径
    QString audioWeb; // 远程: 大文件的 Opus / AAC 副本 (可选)
    QString cover;    // 远程: 相对路径; 本地: 绝对路径 (可选)
    QString thumb;    // 本地: 列表与侧栏用的小封面, 绝对路径 (可选)
    QVector<LyricRef> lyrics;
    bool operator==(const LibraryTrack &) const = default;
};

// 远程音乐库的版本与节点, 与博客 deskLyricsBridge.ts 发的 cdn 字段一致
struct RemoteSource {
    QString tag; // MUSIC_CDN_TAG; 空表示只用本机仓库
    proto::Cdn cdn;
};

class Library : public QObject {
    Q_OBJECT
public:
    // repoRoots: 本机 HXLoLi-Music 仓库 (离线兜底与免下载); musicDirs: 扫描本地歌曲的目录
    Library(QString cacheRoot, QStringList repoRoots, QStringList musicDirs, QObject *parent = nullptr);

    // 重取远程; 本地已经扫过或 rescanLocal 时也重扫本地
    void refresh(bool rescanLocal = false);
    // 第一次调用时载入本地歌并开始监视目录, 之后不再重复
    void loadLocal();
    bool scanning() const { return scanning_; }
    void setMusicDirs(const QStringList &dirs);
    QStringList musicDirs() const { return musicDirs_; }

    const QVector<LibraryTrack> &tracks() const { return tracks_; }
    int indexOf(const QString &id) const;
    const RemoteSource &remote() const { return remote_; }
    QString cacheRoot() const { return cacheRoot_; }

    // 远程文件在本机仓库里的位置, 没有时为空
    QString repoFile(const QString &rel) const;
    // 远程文件的 CF 地址 (带 tag 查询串)
    QUrl remoteUrl(const QString &rel) const;
    QUrl jsdelivrUrl(const QString &rel) const;
    // 界面用的封面地址: 本地文件, 本机仓库, 否则 CF
    QUrl coverUrl(const LibraryTrack &t) const;
    // 列表行与侧栏分组用的小封面, 没有时同 coverUrl
    QUrl thumbUrl(const LibraryTrack &t) const;

signals:
    // 整份替换, 下标可能都变了
    void changed();
    // tracks() 从 first 起是新接上的, 之前的下标不变
    void appended(int first);
    void status(const QString &text);

private:
    void resolveTag();
    void loadPlaylist();
    // quiet: 后台核对 (目录变了), 不显示扫描状态
    void scanLocal(bool quiet = false);
    void applyLocal(QVector<LibraryTrack> found, bool verified);
    void watch(const QStringList &dirs);
    void publish();
    QVector<LibraryTrack> parsePlaylist(const QByteArray &json) const;

    QString cacheRoot_;
    QStringList repoRoots_;
    QStringList musicDirs_;
    QNetworkAccessManager *nam_;
    RemoteSource remote_;
    QVector<LibraryTrack> remoteTracks_;
    QVector<LibraryTrack> localTracks_;
    QVector<LibraryTrack> tracks_;
    quint64 scanToken_ = 0;
    bool localWanted_ = false;
    bool localPublished_ = false; // tracks_ 里已有本地这一段
    bool scanning_ = false;
    // 本地歌载入后才建: 目录有增删时等一会再核对
    QFileSystemWatcher *watcher_ = nullptr;
    QTimer *settle_ = nullptr;
};

} // namespace hxdl
