#include "ui/cache_info.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QLocale>
#include <QPointer>
#include <QThreadPool>

namespace hxdl {

namespace {

struct Kind {
    const char *key;
    const char *name;
    const char *hint;
};

// 缓存根目录的布局见 assets/track_loader.h: files/ 是从曲库下的原文件, tracks/ 放每首歌的字体与 fonts.conf
constexpr Kind kKinds[] = {
    {"files", "曲库文件", "从博客曲库下载的音频, ASS 与字体, 下次播放会重新下载"},
    {"tracks", "歌词渲染目录", "每首歌的字体目录与 fontconfig 缓存, 删掉后打开时重建"},
    {"covers", "封面缩略图", "本地歌曲的封面, 删掉后会重新从标签里读"},
    {"other", "其它", "Qt 着色器缓存等, 可随时删"},
};

QString kindOf(const QFileInfo &top) {
    const QString n = top.fileName();
    if (n == QLatin1String("files"))
        return QStringLiteral("files");
    if (n == QLatin1String("covers") || n == QLatin1String("thumbs"))
        return QStringLiteral("covers");
    if (n == QLatin1String("tracks"))
        return QStringLiteral("tracks");
    return QStringLiteral("other");
}

struct Size {
    qint64 bytes = 0;
    int files = 0;
};

Size measure(const QFileInfo &fi) {
    if (!fi.isDir())
        return {fi.size(), 1};
    Size s;
    QDirIterator it(fi.filePath(), QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        s.bytes += it.fileInfo().size();
        ++s.files;
    }
    return s;
}

} // namespace

CacheInfo::CacheInfo(QString root, QObject *parent) : QObject(parent), root_(std::move(root)) {}

void CacheInfo::refresh() {
    run(QString());
}

void CacheInfo::clear(const QString &key) {
    run(key);
}

QString CacheInfo::human(qint64 bytes) const {
    return QLocale::c().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

void CacheInfo::run(const QString &clearKey) {
    if (busy_)
        return;
    busy_ = true;
    emit changed();
    QPointer<CacheInfo> self(this);
    const QString root = root_;
    QThreadPool::globalInstance()->start([self, root, clearKey] {
        QHash<QString, Size> sizes;
        const QFileInfoList tops =
            QDir(root).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks);
        for (const QFileInfo &top : tops) {
            const QString k = kindOf(top);
            if (!clearKey.isEmpty() && k == clearKey) {
                if (top.isDir())
                    QDir(top.filePath()).removeRecursively();
                else
                    QFile::remove(top.filePath());
                continue;
            }
            const Size s = measure(top);
            sizes[k].bytes += s.bytes;
            sizes[k].files += s.files;
        }
        QVariantList list;
        qint64 total = 0;
        for (const Kind &kind : kKinds) {
            const Size s = sizes.value(QString::fromLatin1(kind.key));
            total += s.bytes;
            list.append(QVariantMap{{QStringLiteral("key"), QString::fromLatin1(kind.key)},
                                    {QStringLiteral("name"), QString::fromUtf8(kind.name)},
                                    {QStringLiteral("hint"), QString::fromUtf8(kind.hint)},
                                    {QStringLiteral("bytes"), s.bytes},
                                    {QStringLiteral("files"), s.files}});
        }
        QMetaObject::invokeMethod(
            self.data(),
            [self, list, total, clearKey] {
                if (!self)
                    return;
                self->entries_ = list;
                self->total_ = total;
                self->busy_ = false;
                emit self->changed();
                if (clearKey == QLatin1String("files") || clearKey == QLatin1String("tracks"))
                    emit self->lyricsCleared();
            },
            Qt::QueuedConnection);
    });
}

} // namespace hxdl
