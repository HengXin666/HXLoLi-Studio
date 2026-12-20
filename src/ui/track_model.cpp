#include "ui/track_model.h"

#include "library/library.h"
#include "player/player.h"

#include <QHash>
#include <QVariantMap>
#include <algorithm>

namespace hxdl {

TrackModel::TrackModel(Library *lib, Player *player, QObject *parent)
    : QAbstractListModel(parent), lib_(lib), player_(player) {
    connect(lib_, &Library::changed, this, [this] {
        beginResetModel();
        keys_.clear();
        addKeys(0);
        rows_ = int(lib_->tracks().size());
        current_ = player_->current();
        endResetModel();
    });
    // 本地歌接在后面: 只插入新行, 列表的滚动位置与已建的行不动
    connect(lib_, &Library::appended, this, [this](int first) {
        const int n = int(lib_->tracks().size());
        if (first != rows_) { // 不该发生: 按整份替换处理
            beginResetModel();
            keys_.clear();
            addKeys(0);
            rows_ = n;
            current_ = player_->current();
            endResetModel();
            return;
        }
        if (n <= first)
            return;
        addKeys(first); // 代理在 endInsertRows 里就要过滤新行
        beginInsertRows({}, first, n - 1);
        rows_ = n;
        current_ = player_->current();
        endInsertRows();
    });
    connect(player_, &Player::trackChanged, this, [this] {
        const int old = current_;
        current_ = player_->current();
        for (int r : {old, current_})
            if (r >= 0 && r < rowCount())
                emit dataChanged(index(r), index(r), {Current});
    });
}

void TrackModel::addKeys(int from) {
    const auto &all = lib_->tracks();
    keys_.erase(keys_.begin() + std::min<qsizetype>(from, qsizetype(keys_.size())), keys_.end());
    keys_.reserve(size_t(all.size()));
    for (int i = from; i < all.size(); ++i) {
        const LibraryTrack &t = all[i];
        keys_.push_back(RowKeys{
            collator_.sortKey(t.title), collator_.sortKey(t.artist), collator_.sortKey(t.album),
            collator_.sortKey(t.folder), collator_.sortKey(t.artist.isEmpty() ? QStringLiteral("未知歌手") : t.artist),
            QString(t.title + QLatin1Char(' ') + t.artist + QLatin1Char(' ') + t.group + QLatin1Char(' ') + t.album)
                .toLower()});
    }
}

int TrackModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : rows_;
}

QVariant TrackModel::data(const QModelIndex &index, int role) const {
    const auto &all = lib_->tracks();
    if (!index.isValid() || index.row() >= rows_)
        return {};
    const LibraryTrack &t = all[index.row()];
    switch (role) {
    case Title: return t.title;
    case Artist: return t.artist;
    case Group: return t.group;
    case Album: return t.origin == Origin::Local ? t.album : t.group; // 列表里 "专辑 / 番剧" 一列
    case Folder: return t.folder;
    case Local: return t.origin == Origin::Local;
    case Cover: return lib_->thumbUrl(t);
    case LyricCount: return int(t.lyrics.size());
    case LibIndex: return index.row();
    case Current: return index.row() == current_;
    case Duration: return t.durationMs;
    case AddedAt: return t.addedAt;
    case SearchText: return keys_[size_t(index.row())].hay;
    default: return {};
    }
}

QHash<int, QByteArray> TrackModel::roleNames() const {
    return {{Title, "title"},       {Artist, "artist"},     {Group, "group"},           {Album, "album"},
            {Folder, "folder"},     {Local, "local"},       {Cover, "cover"},           {LyricCount, "lyricCount"},
            {LibIndex, "libIndex"}, {Current, "isCurrent"}, {SearchText, "searchText"}, {Duration, "duration"},
            {AddedAt, "addedAt"}};
}

TrackFilter::TrackFilter(TrackModel *src, Library *lib, Player *player, QObject *parent)
    : QSortFilterProxyModel(parent), src_(src), lib_(lib), player_(player) {
    setSourceModel(src);
    setDynamicSortFilter(false); // 只在换排序方式与曲库刷新时排, 播放中不动
    connect(this, &QAbstractItemModel::modelReset, this, &TrackFilter::countChanged);
    connect(this, &QAbstractItemModel::rowsInserted, this, &TrackFilter::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &TrackFilter::countChanged);
    connect(player_, &Player::trackChanged, this, &TrackFilter::countChanged);
    connect(lib_, &Library::changed, this, [this] {
        rebuildGroups();
        sort(0);
    });
    // 插入的行排在末尾; 扫描结果已按文件夹再按歌名排好, 只有别的排法才要重排
    connect(lib_, &Library::appended, this, [this] {
        rebuildGroups();
        if (sortBy_ != SortBy::Default || groupBy_ != GroupBy::Folder)
            sort(0);
    });
    connect(lib_, &Library::status, this, &TrackFilter::scanningChanged);
    rebuildGroups();
    sort(0);
}

bool TrackFilter::originAccepts(bool local) const {
    return !((origin_ == 1 && local) || (origin_ == 2 && !local));
}

QString TrackFilter::groupOf(const LibraryTrack &t) const {
    if (t.origin != Origin::Local)
        return t.group;
    switch (groupBy_) {
    case GroupBy::Album: return t.album;
    case GroupBy::Artist: return t.artist.isEmpty() ? QStringLiteral("未知歌手") : t.artist;
    case GroupBy::Folder: break;
    }
    return t.folder;
}

void TrackFilter::setQuery(const QString &q) {
    if (q == query_)
        return;
    // 搜索要覆盖本地歌
    if (!q.isEmpty())
        lib_->loadLocal();
    beginFilterChange();
    query_ = q;
    words_ = q.toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    endFilterChange(Direction::Rows);
    emit filterChanged();
}

void TrackFilter::setGroup(const QString &g) {
    if (g == group_)
        return;
    beginFilterChange();
    group_ = g;
    endFilterChange(Direction::Rows);
    emit filterChanged();
}

void TrackFilter::setOrigin(int o) {
    if (o == origin_)
        return;
    if (o == 2)
        lib_->loadLocal();
    beginFilterChange();
    origin_ = o;
    group_.clear();
    endFilterChange(Direction::Rows);
    rebuildGroups();
    emit filterChanged();
}

void TrackFilter::setGroupBy(int g) {
    const GroupBy v = GroupBy(std::clamp(g, 0, 2));
    if (v == groupBy_)
        return;
    beginFilterChange();
    groupBy_ = v;
    group_.clear();
    endFilterChange(Direction::Rows);
    rebuildGroups();
    emit filterChanged();
}

void TrackFilter::setSortBy(int s) {
    const SortBy v = SortBy(std::clamp(s, 0, 4));
    if (v == sortBy_)
        return;
    sortBy_ = v;
    invalidate();
    sort(0);
    emit filterChanged();
}

bool TrackFilter::scanning() const {
    return lib_->scanning();
}

void TrackFilter::loadLocal() {
    lib_->loadLocal();
}

int TrackFilter::currentRow() const {
    const int lib = player_->current();
    if (lib < 0)
        return -1;
    return mapFromSource(sourceModel()->index(lib, 0)).row();
}

void TrackFilter::play(int row) {
    QList<int> queue;
    for (int r = 0; r < rowCount(); ++r)
        queue << mapToSource(index(r, 0)).row();
    if (row >= 0 && row < queue.size())
        player_->playIndex(queue[row], queue);
}

bool TrackFilter::filterAcceptsRow(int row, const QModelIndex &parent) const {
    const auto &all = lib_->tracks();
    if (parent.isValid() || row >= all.size())
        return false;
    const LibraryTrack &t = all[row];
    if (!originAccepts(t.origin == Origin::Local))
        return false;
    if (!group_.isEmpty() && groupOf(t) != group_)
        return false;
    if (words_.isEmpty())
        return true;
    const QString &hay = src_->keys(row).hay;
    return std::all_of(words_.begin(), words_.end(), [&](const QString &w) { return hay.contains(w); });
}

const QCollatorSortKey &TrackFilter::groupKey(const RowKeys &k) const {
    switch (groupBy_) {
    case GroupBy::Album: return k.album;
    case GroupBy::Artist: return k.artistGroup;
    case GroupBy::Folder: break;
    }
    return k.folder;
}

bool TrackFilter::lessThan(const QModelIndex &a, const QModelIndex &b) const {
    const auto &all = lib_->tracks();
    const LibraryTrack &x = all[a.row()];
    const LibraryTrack &y = all[b.row()];
    const RowKeys &kx = src_->keys(a.row());
    const RowKeys &ky = src_->keys(b.row());
    switch (sortBy_) {
    case SortBy::Title:
        if (const int c = kx.title.compare(ky.title))
            return c < 0;
        break;
    case SortBy::Artist:
        if (const int c = kx.artist.compare(ky.artist))
            return c < 0;
        if (const int c = kx.album.compare(ky.album))
            return c < 0;
        break;
    case SortBy::Added:
        if (x.addedAt != y.addedAt)
            return x.addedAt > y.addedAt; // 新的在前
        break;
    case SortBy::Duration:
        if (x.durationMs != y.durationMs)
            return x.durationMs < y.durationMs;
        break;
    case SortBy::Default:
        // 博客曲库保持 playlist.json 的顺序, 本地按分组再按标题
        if ((x.origin == Origin::Local) != (y.origin == Origin::Local))
            return x.origin != Origin::Local;
        if (x.origin == Origin::Local) {
            if (const int c = groupKey(kx).compare(groupKey(ky)))
                return c < 0;
            if (const int c = kx.title.compare(ky.title))
                return c < 0;
        }
        break;
    }
    return a.row() < b.row();
}

// 侧栏分组: 名字, 封面 (组里第一张), 曲目数; 顺序同第一次出现
void TrackFilter::rebuildGroups() {
    QVariantList out;
    QHash<QString, int> at;
    for (const LibraryTrack &t : lib_->tracks()) {
        if (!originAccepts(t.origin == Origin::Local))
            continue;
        const QString g = groupOf(t);
        auto it = at.find(g);
        if (it == at.end()) {
            it = at.insert(g, int(out.size()));
            out << QVariantMap{{QStringLiteral("name"), g},
                               {QStringLiteral("cover"), QUrl()},
                               {QStringLiteral("count"), 0},
                               {QStringLiteral("local"), t.origin == Origin::Local}};
        }
        QVariantMap m = out[*it].toMap();
        m[QStringLiteral("count")] = m.value(QStringLiteral("count")).toInt() + 1;
        if (m.value(QStringLiteral("cover")).toUrl().isEmpty())
            m[QStringLiteral("cover")] = lib_->thumbUrl(t);
        out[*it] = m;
    }
    if (out != groups_) {
        groups_ = out;
        emit groupsChanged();
    }
}

} // namespace hxdl
