// 当前歌词行: 按播放时钟只在下一句开始时醒一次, 暂停与无歌词时不醒; 灵动岛经 lyrics watch 订阅它
#pragma once

#include "lyrics/plain_lyrics.h"

#include <QByteArray>
#include <QObject>
#include <QTimer>
#include <functional>

namespace hxdl {

class LyricFeed : public QObject {
    Q_OBJECT
public:
    struct Clock {
        bool valid = false;
        qint64 timeMs = 0; // 歌词时间, 已含偏移
        bool playing = false;
        double rate = 1;
    };

    explicit LyricFeed(std::function<Clock()> clock, QObject *parent = nullptr);

    // 一首歌的歌词齐了; 同一首重复给只在内容变了时重发
    void setLyrics(const QString &title, std::vector<PlainLine> lines);
    void clear();
    // 时钟变了 (进度样本, 播放暂停, 跳转): 重算当前行并排下一次醒来
    void sync();

    int index() const { return index_; }
    bool hasLyrics() const { return !lines_.empty(); }
    // 一行 JSON: {title, prev, line, next, translation}; 没有歌词时为 {}
    QByteArray snapshot() const;
    // 下一次醒来前还有多少毫秒, 不醒为 -1 (测试用)
    int wakeInMs() const { return timer_.isActive() ? timer_.remainingTime() : -1; }

signals:
    void changed();

private:
    void setIndex(int i);

    std::function<Clock()> clock_;
    QString title_;
    std::vector<PlainLine> lines_;
    int index_ = -1;
    QTimer timer_;
};

} // namespace hxdl
