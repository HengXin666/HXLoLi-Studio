#include "app/lyrics_session.h"

#include "window/overlay_hub.h"

#include <QDateTime>
#include <QFile>
#include <cmath>

namespace hxdl {

namespace {
constexpr int kGoneIdleMs = 10000;
// 暂停/无字幕时, 下一句开始前多早醒来
constexpr int kLeadMs = 5;
// 无字幕且播放中时最长睡多久 (时钟样本也会唤醒)
constexpr int kMaxSleepMs = 5000;
const proto::Track *loadingOrReady(const TrackState &s) {
    if (const auto *l = std::get_if<Loading>(&s))
        return &l->track;
    if (const auto *r = std::get_if<Ready>(&s))
        return &r->track;
    return nullptr;
}

} // namespace

const char *phaseName(Phase p) {
    switch (p) {
    case Phase::Idle: return "idle";
    case Phase::Loading: return "loading";
    case Phase::Playing: return "playing";
    case Phase::Paused: return "paused";
    case Phase::Hidden: return "hidden";
    case Phase::Error: return "error";
    }
    return "?";
}

LyricsSession::LyricsSession(OverlayHub *window, SessionOptions opt, QObject *parent)
    : QObject(parent), window_(window), opt_(std::move(opt)), bridge_(opt_.port),
      loader_(opt_.cacheRoot, opt_.localMusicRoots), worker_(new RenderWorker), feed_([this] {
          return LyricFeed::Clock{clock_.valid(), lyricTimeMs(), clock_.valid() && clock_.playing(), clock_.rate()};
      }) {
    parsePool_.setMaxThreadCount(1);
    qRegisterMetaType<TrackAssets>();
    qRegisterMetaType<EventIndex>();
    qRegisterMetaType<FrameRequest>();
    worker_->setMaxCanvasScale(opt_.maxCanvasScale);
    worker_->moveToThread(&renderThread_);
    connect(&renderThread_, &QThread::finished, worker_, &QObject::deleteLater);
    renderThread_.setObjectName(QStringLiteral("hxdl-render"));
    renderThread_.start();

    timer_.setSingleShot(true);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &LyricsSession::tick);
    goneTimer_.setSingleShot(true);
    connect(&goneTimer_, &QTimer::timeout, this, [this] { goIdle("page gone"); });

    connect(&bridge_, &BridgeServer::message, this, [this](const proto::Message &m) { onMessage(m, Source::Bridge); });
    connect(&bridge_, &BridgeServer::clientGone, this, [this] {
        if (owner_ != Source::Bridge)
            return;
        // 暂停画面, 给页面刷新或换 Leader 留时间
        clock_.reset();
        feed_.sync();
        goneTimer_.start(kGoneIdleMs);
        reportPhase();
    });

    connect(&loader_, &TrackLoader::ready, this, [this](const TrackAssets &a) {
        // 已 Ready 时再来: 后台核对后远端变了, 旧歌词留在屏上, 新的解析完再换
        const proto::Track *cur = loadingOrReady(track_);
        if (!cur || cur->trackId != a.trackId || cur->version() != a.version)
            return;
        if (std::holds_alternative<Ready>(track_))
            ++loadToken_;
        parseLines(a);
        QMetaObject::invokeMethod(worker_, "loadTrack", Qt::QueuedConnection, Q_ARG(hxdl::TrackAssets, a),
                                  Q_ARG(quint64, loadToken_));
    });
    connect(&loader_, &TrackLoader::failed, this, [this](const QString &, const QString &why) {
        if (const auto *l = std::get_if<Loading>(&track_))
            setTrackState(Failed{l->track, why});
    });
    connect(&loader_, &TrackLoader::imagesDone, this, [this](const QString &, int ok, int missing) {
        if (ok > 0) {
            forceNext_ = true;
            schedule(0);
        }
        if (missing > 0)
            bridge_.sendStatus(proto::status(QString::fromLatin1(phaseName(phase())), QString(),
                                             QStringLiteral("%1 images missing").arg(missing)));
    });
    connect(worker_, &RenderWorker::trackLoaded, this, [this](quint64 token, const EventIndex &idx, double ms) {
        const proto::Track *cur = loadingOrReady(track_);
        if (token != loadToken_ || !cur)
            return;
        qInfo("[session] track parsed in %.0f ms, %zu events", ms, idx.starts.size());
        setTrackState(Ready{*cur, idx});
    });
    connect(worker_, &RenderWorker::trackFailed, this, [this](quint64 token, const QString &why) {
        if (const proto::Track *cur = loadingOrReady(track_); cur && token == loadToken_)
            setTrackState(Failed{*cur, why});
    });
    connect(worker_, &RenderWorker::frameReady, this, &LyricsSession::onFrame);
    connect(worker_, &RenderWorker::frameStats, this, [this](double blend, double compose, double k) {
        ++counters_.frames;
        counters_.blendMs += blend;
        counters_.composeMs += compose;
        counters_.canvasScale = k;
    });
    reportPhase();
}

LyricsSession::~LyricsSession() {
    parsePool_.waitForDone();
    renderThread_.quit();
    renderThread_.wait();
}

void LyricsSession::parseLines(const TrackAssets &a) {
    const QString version = a.trackId + QLatin1Char('@') + a.version;
    const QString file = a.assFile;
    parsePool_.start([this, version, file] {
        QFile f(file);
        QString text = f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
        if (text.startsWith(QChar(0xfeff)))
            text.remove(0, 1);
        PlainLyrics parsed = parsePlainLyrics(text);
        QMetaObject::invokeMethod(this, [this, version, lines = std::move(parsed.lines)]() mutable {
            const proto::Track *cur = loadingOrReady(track_);
            if (!cur || cur->trackId + QLatin1Char('@') + cur->version() != version)
                return; // 已经换歌
            qInfo("[session] %zu plain lyric lines", lines.size());
            parsedVersion_ = version;
            feed_.setLyrics(cur->title, std::move(lines));
        });
    });
}

Phase LyricsSession::phase() const {
    if (!window_->isVisible())
        return Phase::Hidden;
    return std::visit(
        [this](const auto &s) {
            using T = std::decay_t<decltype(s)>;
            if constexpr (std::is_same_v<T, NoTrack>)
                return Phase::Idle;
            else if constexpr (std::is_same_v<T, Loading>)
                return Phase::Loading;
            else if constexpr (std::is_same_v<T, Failed>)
                return Phase::Error;
            else
                return clock_.playing() ? Phase::Playing : Phase::Paused;
        },
        track_);
}

void LyricsSession::reportPhase() {
    const Phase p = phase();
    if (reported_ == p)
        return;
    reported_ = p;
    QString trackId;
    QString detail;
    std::visit(
        [&](const auto &s) {
            using T = std::decay_t<decltype(s)>;
            if constexpr (!std::is_same_v<T, NoTrack>)
                trackId = s.track.trackId;
            if constexpr (std::is_same_v<T, Failed>)
                detail = s.why;
        },
        track_);
    qInfo("[session] phase -> %s %s", phaseName(p), qPrintable(detail));
    window_->setStatusText(p == Phase::Loading ? QStringLiteral("歌词加载中…")
                           : p == Phase::Error ? QStringLiteral("歌词加载失败")
                                               : QString());
    bridge_.sendStatus(proto::status(QString::fromLatin1(phaseName(p)), trackId, detail));
    emit phaseChanged(p);
}

void LyricsSession::setTrackState(TrackState s) {
    track_ = std::move(s);
    if (const proto::Track *cur = loadingOrReady(track_);
        !cur || cur->trackId + QLatin1Char('@') + cur->version() != parsedVersion_) {
        parsedVersion_.clear();
        feed_.clear();
    }
    forceNext_ = true;
    if (!std::holds_alternative<Ready>(track_)) {
        timer_.stop();
        // 换歌时立刻清空: 作废还在渲染线程里的上一首的帧, 否则它回来后会卡在屏上
        ++seq_;
        window_->setFrame(QImage());
        showing_ = false;
    }
    reportPhase();
    schedule(0);
}

void LyricsSession::goIdle(const char *why) {
    qInfo("[session] idle: %s", why);
    loader_.cancel();
    ++loadToken_;
    QMetaObject::invokeMethod(worker_, "unloadTrack", Qt::QueuedConnection);
    clock_.reset();
    setTrackState(NoTrack{});
}

void LyricsSession::feed(const proto::Message &msg, Source from) {
    onMessage(msg, from);
}

void LyricsSession::onMessage(const proto::Message &msg, Source from) {
    if (from == Source::Bridge)
        goneTimer_.stop();
    std::visit(
        [this, from](const auto &m) {
            using T = std::decay_t<decltype(m)>;
            if constexpr (std::is_same_v<T, proto::Hello>) {
                reported_.reset(); // 新连接要收到一次当前状态
            } else if constexpr (std::is_same_v<T, proto::Track>) {
                if (owner_ != from) {
                    qInfo("[session] owner -> %s", from == Source::Player ? "player" : "bridge");
                    owner_ = from;
                    clock_.reset();
                }
                onTrack(m);
            } else if (owner_ != from) {
                return; // 另一个来源的进度与停止不影响当前曲目
            } else if constexpr (std::is_same_v<T, proto::State>) {
                onState(m);
            } else {
                goIdle(qPrintable(QStringLiteral("stop: ") + m.reason));
            }
        },
        msg);
    reportPhase();
}

void LyricsSession::onTrack(const proto::Track &t) {
    offsetMs_ = t.offsetMs;
    const proto::Track *cur = std::visit(
        [](const auto &s) -> const proto::Track * {
            if constexpr (std::is_same_v<std::decay_t<decltype(s)>, NoTrack>)
                return nullptr;
            else
                return &s.track;
        },
        track_);
    // 同一份歌词 (心跳重发, 换 Leader) 不重载; 出错的同一份也重试
    if (cur && cur->sameLyric(t) && !std::holds_alternative<Failed>(track_))
        return;
    ++loadToken_;
    QMetaObject::invokeMethod(worker_, "unloadTrack", Qt::QueuedConnection);
    setTrackState(Loading{t});
    loader_.load(t);
}

void LyricsSession::onState(const proto::State &s) {
    offsetMs_ = s.offsetMs;
    const auto c = clock_.update({s.positionMs, s.playing, s.rate, s.sentAtEpochMs, s.seek},
                                 PlaybackClock::Steady::now(), double(QDateTime::currentMSecsSinceEpoch()));
    if (!c.hard) {
        ++counters_.driftN;
        counters_.driftAbsMs += std::abs(c.driftMs);
        ++driftN_;
        driftAbsSum_ += std::abs(c.driftMs);
        driftAbsMax_ = std::max(driftAbsMax_, std::abs(c.driftMs));
        if (driftN_ % 20 == 0)
            qInfo("[sync] drift over %d samples: mean |d| %.1f ms, max %.1f ms (last %+.1f)", driftN_,
                  driftAbsSum_ / driftN_, driftAbsMax_, c.driftMs);
    } else {
        qInfo("[sync] %s at %.0f ms (drift %+.1f ms)%s", s.playing ? "play" : "pause", s.positionMs, c.driftMs,
              s.seek ? " seek" : "");
        forceNext_ = true;
    }
    feed_.sync();
    reportPhase();
    schedule(0);
}

void LyricsSession::setMaxCanvasScale(double k) {
    QMetaObject::invokeMethod(worker_, "setMaxCanvasScale", Qt::QueuedConnection, Q_ARG(double, k));
    forceNext_ = true;
    schedule(0);
}

void LyricsSession::windowChanged() {
    forceNext_ = true;
    reportPhase();
    schedule(0);
}

qint64 LyricsSession::lyricTimeMs() const {
    return std::max<qint64>(0, qint64(std::floor(clock_.positionMs(PlaybackClock::Steady::now()) + offsetMs_)));
}

void LyricsSession::schedule(int delayMs) {
    if (delayMs <= 0) {
        timer_.stop();
        // 回到事件循环再画, 同一轮里多条消息只触发一次
        QMetaObject::invokeMethod(this, &LyricsSession::tick, Qt::QueuedConnection);
        return;
    }
    timer_.start(delayMs);
}

void LyricsSession::tick() {
    const auto *ready = std::get_if<Ready>(&track_);
    if (!ready || !clock_.valid() || !window_->isVisible())
        return; // 零唤醒: 等下一条消息或窗口回来
    if (inFlight_) {
        wantFrame_ = true;
        return;
    }
    const qint64 t = lyricTimeMs();
    const bool active = ready->index.activeAt(t);
    if (!active && !showing_ && !forceNext_) {
        // 两句之间: 不渲染, 睡到下一句开始
        if (clock_.playing()) {
            const qint64 next = ready->index.nextStartAfter(t);
            if (next >= 0)
                schedule(int(std::min<double>(kMaxSleepMs, std::max(1.0, (next - t - kLeadMs) / clock_.rate()))));
        }
        return;
    }
    FrameRequest req;
    req.seq = ++seq_;
    req.timeMs = t;
    req.dpr = window_->devicePixelRatio();
    req.devicePx = window_->lyricsSize() * req.dpr;
    req.force = forceNext_;
    ++counters_.requests;
    counters_.outPx = req.devicePx;
    forceNext_ = false;
    inFlight_ = true;
    QMetaObject::invokeMethod(worker_, "render", Qt::QueuedConnection, Q_ARG(hxdl::FrameRequest, req));
}

void LyricsSession::onFrame(quint64 seq, const QImage &image, bool changed, double renderMs, const QRectF &drawn) {
    inFlight_ = false;
    ++frames_;
    renderMsSum_ += renderMs;
    if (frames_ % 600 == 0)
        qInfo("[render] %d frames, mean %.2f ms", frames_, renderMsSum_ / frames_);
    if (seq == seq_ && changed) {
        window_->setFrame(image, drawn);
        showing_ = !image.isNull();
    }
    if (wantFrame_) {
        wantFrame_ = false;
        schedule(0);
        return;
    }
    if (clock_.playing() && std::holds_alternative<Ready>(track_))
        schedule(std::max(1, int(1000.0 / std::max(1, opt_.maxFps) - renderMs)));
}

} // namespace hxdl
