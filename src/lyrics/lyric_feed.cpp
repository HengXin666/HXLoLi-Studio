#include "lyrics/lyric_feed.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <cmath>

namespace hxdl {

LyricFeed::LyricFeed(std::function<Clock()> clock, QObject *parent) : QObject(parent), clock_(std::move(clock)) {
    timer_.setSingleShot(true);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &LyricFeed::sync);
}

void LyricFeed::setLyrics(const QString &title, std::vector<PlainLine> lines) {
    if (title == title_ && lines == lines_)
        return;
    title_ = title;
    lines_ = std::move(lines);
    index_ = -2; // 下面的 sync 一定发一次
    sync();
    if (index_ == -2)
        setIndex(-1);
}

void LyricFeed::clear() {
    timer_.stop();
    const bool had = !lines_.empty() || !title_.isEmpty();
    lines_.clear();
    title_.clear();
    index_ = -1;
    if (had)
        emit changed();
}

void LyricFeed::sync() {
    timer_.stop();
    const Clock c = clock_ ? clock_() : Clock{};
    if (lines_.empty() || !c.valid)
        return;
    const int i = currentLineIndex(lines_, c.timeMs);
    setIndex(i);
    if (!c.playing || c.rate <= 0 || i + 1 >= int(lines_.size()))
        return;
    const double wait = double(lines_[size_t(i + 1)].startMs - c.timeMs) / c.rate;
    timer_.start(std::max(1, int(std::ceil(wait))));
}

void LyricFeed::setIndex(int i) {
    if (i == index_)
        return;
    index_ = i;
    emit changed();
}

QByteArray LyricFeed::snapshot() const {
    if (lines_.empty())
        return QByteArrayLiteral("{}");
    const auto text = [this](int i) { return i >= 0 && i < int(lines_.size()) ? lines_[size_t(i)].text : QString(); };
    const int i = std::max(-1, index_);
    QJsonObject o{{QStringLiteral("title"), title_},
                  {QStringLiteral("prev"), text(i - 1)},
                  {QStringLiteral("line"), text(i)},
                  {QStringLiteral("next"), text(i + 1)}};
    if (i >= 0 && !lines_[size_t(i)].translation.isEmpty())
        o.insert(QStringLiteral("translation"), lines_[size_t(i)].translation);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

} // namespace hxdl
