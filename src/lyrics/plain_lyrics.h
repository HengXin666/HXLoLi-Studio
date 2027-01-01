// 朴素歌词: 从逐字预渲染的 ASS 还原 "一行一句 + 翻译", 照博客 src/utils/music/plainLyrics.ts 的几何规则
#pragma once

#include <QString>
#include <QtGlobal>
#include <vector>

namespace hxdl {

struct PlainLine {
    qint64 startMs = 0;
    qint64 endMs = 0;
    QString text;
    QString translation; // 同时出现的翻译行, 没有为空

    bool operator==(const PlainLine &) const = default;
};

struct PlainLyrics {
    std::vector<PlainLine> lines; // 按开始时间排好
    int rubyCount = 0;            // 挂上的注音数; 0 表示这份歌词没有注音
};

// ASS 全文 -> 朴素歌词; 纯函数, 五六万条事件的 KFX 歌词也只解析一次
PlainLyrics parsePlainLyrics(const QString &ass);
// 当前行: 已开始的最后一行; 还没开始时为 -1
int currentLineIndex(const std::vector<PlainLine> &lines, qint64 ms);

} // namespace hxdl
