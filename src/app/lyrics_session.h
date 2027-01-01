// 歌词会话: 页面消息 -> 加载资源 -> 按播放时钟调度渲染 -> 交给浮层窗口. 状态见 Phase
#pragma once

#include "assets/track_loader.h"
#include "bridge/bridge_server.h"
#include "lyrics/lyric_feed.h"
#include "lyrics/render_worker.h"
#include "sync/playback_clock.h"

#include <QElapsedTimer>
#include <QObject>
#include <QThread>
#include <QThreadPool>
#include <QTimer>
#include <optional>
#include <variant>

namespace hxdl {

class OverlayHub;

struct SessionOptions {
    quint16 port = 47821;
    int maxFps = 30;
    QString cacheRoot;
    QStringList localMusicRoots;
    double maxCanvasScale = 1.5;
};

// 资源区: 没有曲目 / 正在加载 / 可渲染 / 出错; 播放与否来自 PlaybackClock, 隐藏与否来自窗口
struct NoTrack {};
struct Loading {
    proto::Track track;
};
struct Ready {
    proto::Track track;
    EventIndex index;
};
struct Failed {
    proto::Track track;
    QString why;
};
using TrackState = std::variant<NoTrack, Loading, Ready, Failed>;

enum class Phase { Idle, Loading, Playing, Paused, Hidden, Error };

// 渲染计数, 只累加; 性能页按秒取差值
struct RenderCounters {
    quint64 frames = 0;     // 合成出新图的帧
    quint64 requests = 0;   // 发给渲染线程的帧 (含 libass 报未变化的)
    double blendMs = 0;     // libass + 混合
    double composeMs = 0;   // 裁剪缩放
    double canvasScale = 1; // 当前画布倍数
    double driftAbsMs = 0;  // 平滑校正样本的 |偏差| 之和
    quint64 driftN = 0;
    QSize outPx; // 最近一帧的输出尺寸 (物理像素)
};
// 消息来源: 博客页面 (WebSocket) 或本机播放器; 最后发来曲目的那个拥有时钟
enum class Source { Bridge, Player };
const char *phaseName(Phase p);

class LyricsSession : public QObject {
    Q_OBJECT
public:
    LyricsSession(OverlayHub *window, SessionOptions opt, QObject *parent = nullptr);
    ~LyricsSession() override;

    Phase phase() const;
    // 窗口重建或换屏后调用: 按新尺寸重画
    void windowChanged();
    void setMaxCanvasScale(double k);
    // 本机播放器的曲目与进度, 与页面消息同一形状
    void feed(const proto::Message &msg, Source from);
    const RenderCounters &counters() const { return counters_; }
    // 当前歌词行 (纯文本), 桌面歌词隐藏时也跟着走
    LyricFeed *lyricFeed() { return &feed_; }
    QString ownerName() const {
        return owner_ == Source::Player ? QStringLiteral("播放器") : QStringLiteral("博客页面");
    }

signals:
    void phaseChanged(hxdl::Phase p);

private:
    void onMessage(const proto::Message &msg, Source from);
    void onTrack(const proto::Track &t);
    void onState(const proto::State &s);
    void goIdle(const char *why);
    void setTrackState(TrackState s);
    void reportPhase();
    // 把这份 ASS 还原成一行一句交给 feed_, 在后台线程解析
    void parseLines(const TrackAssets &a);

    // 调度: 播放中按帧率, 无字幕时睡到下一句, 暂停时只补一帧
    void schedule(int delayMs);
    void tick();
    void onFrame(quint64 seq, const QImage &image, bool changed, double renderMs, const QRectF &drawn);
    qint64 lyricTimeMs() const;

    OverlayHub *window_;
    SessionOptions opt_;
    BridgeServer bridge_;
    TrackLoader loader_;
    PlaybackClock clock_;
    QThread renderThread_;
    RenderWorker *worker_;

    TrackState track_ = NoTrack{};
    quint64 loadToken_ = 0;
    double offsetMs_ = 0;
    Source owner_ = Source::Bridge;
    RenderCounters counters_;
    LyricFeed feed_;
    QThreadPool parsePool_;
    QString parsedVersion_; // feed_ 里是哪份歌词 (trackId + version)

    QTimer timer_;
    QTimer goneTimer_; // 页面断开后多久回到 Idle
    quint64 seq_ = 0;
    bool inFlight_ = false;  // 渲染线程正在做一帧
    bool wantFrame_ = false; // 做完这帧后马上再要一帧
    bool forceNext_ = true;  // 下一帧强制合成 (新曲目, 换尺寸, seek)
    bool showing_ = false;   // 窗口上现在有歌词
    std::optional<Phase> reported_;

    // 漂移统计 (平滑校正的样本)
    int driftN_ = 0;
    double driftAbsSum_ = 0;
    double driftAbsMax_ = 0;
    // 渲染耗时统计
    int frames_ = 0;
    double renderMsSum_ = 0;
};

} // namespace hxdl
