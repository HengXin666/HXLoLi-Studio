#include "ui/perf_trace.h"

#include "library/library.h"

#include <QCoreApplication>
#include <QFile>
#include <QQmlProperty>
#include <QQuickWindow>
#include <QTimer>
#include <algorithm>
#include <ctime>
#include <unistd.h>
#include <utility>

namespace hxdl {

namespace {

double bootMs() {
    timespec ts{};
    clock_gettime(CLOCK_BOOTTIME, &ts);
    return double(ts.tv_sec) * 1000.0 + double(ts.tv_nsec) / 1e6;
}

// /proc/self/stat 第 22 项: 进程启动时刻 (开机以来的时钟滴答, 与 CLOCK_BOOTTIME 同基准)
double processStartMs() {
    QFile f(QStringLiteral("/proc/self/stat"));
    if (!f.open(QIODevice::ReadOnly))
        return bootMs();
    const QByteArray s = f.readAll();
    const QList<QByteArray> v = s.mid(s.lastIndexOf(')') + 2).split(' ');
    if (v.size() < 20)
        return bootMs();
    return v[19].toDouble() * 1000.0 / double(sysconf(_SC_CLK_TCK));
}

} // namespace

PerfTrace *PerfTrace::instance() {
    static PerfTrace *t = new PerfTrace;
    return t;
}

PerfTrace::PerfTrace() {
    const QString path = qEnvironmentVariable("HXDL_PERF_LOG");
    if (path.isEmpty())
        return;
    auto f = std::make_unique<QFile>(path);
    if (!f->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        qWarning("[perf] cannot open %s", qPrintable(path));
        return;
    }
    file_ = std::move(f);
    scripted_ = qEnvironmentVariable("HXDL_PERF_SCRIPT") == QLatin1String("1");
    startMs_ = processStartMs();
    log(QStringLiteral("start pid=%1 (ms since process start, start time has clock-tick precision)")
            .arg(QCoreApplication::applicationPid()));
}

PerfTrace::~PerfTrace() = default;

double PerfTrace::now() const {
    return bootMs() - startMs_;
}

void PerfTrace::log(const QString &line) {
    if (!file_)
        return;
    file_->write(QString::asprintf("%10.1f ", now()).toUtf8() + line.toUtf8() + '\n');
    file_->flush();
}

void PerfTrace::watchLibraryBegin(const Library *lib) {
    if (!file_)
        return;
    connect(lib, &Library::changed, this, [this] { publishFrom_ = now(); });
    connect(lib, &Library::appended, this, [this] { publishFrom_ = now(); });
}

void PerfTrace::watchLibraryEnd(const Library *lib) {
    if (!file_)
        return;
    auto done = [this, lib](const char *how) {
        const auto &all = lib->tracks();
        const auto local =
            std::count_if(all.begin(), all.end(), [](const auto &t) { return t.origin == Origin::Local; });
        log(QStringLiteral("library publish=%1 remote=%2 local=%3 sync_ms=%4")
                .arg(QLatin1String(how))
                .arg(qlonglong(all.size() - local))
                .arg(qlonglong(local))
                .arg(now() - publishFrom_, 0, 'f', 1));
    };
    connect(lib, &Library::changed, this, [done] { done("reset"); });
    connect(lib, &Library::appended, this, [done] { done("append"); });
}

void PerfTrace::attach(QQuickWindow *win) {
    if (!file_ || win_)
        return;
    win_ = win;
    // 渲染线程上直接记时刻; 窗口内再请求下一帧
    connect(win, &QQuickWindow::frameSwapped, this, [this] { onFrame(); }, Qt::DirectConnection);
    QQmlProperty(win, QStringLiteral("page")).connectNotifySignal(this, SLOT(onPage()));
    // HXDL_PERF_SHOT_AFTER=<ms>: 不跑脚本时过这么久存一张 (如用 --open 打开文章后看编辑器)
    if (const int after = qEnvironmentVariableIntValue("HXDL_PERF_SHOT_AFTER"); after > 0)
        QTimer::singleShot(after, this, [this] { shot(QStringLiteral("after")); });
}

void PerfTrace::onFrame() {
    const double t = now();
    bool first = false;
    {
        QMutexLocker lock(&mutex_);
        if (frames_.size() > 8192)
            frames_.remove(0, 4096);
        frames_ << t;
        first = !std::exchange(firstFrame_, true);
    }
    if (first)
        QMetaObject::invokeMethod(
            this, [this, t] { log(QStringLiteral("first-frame at=%1").arg(t, 0, 'f', 1)); }, Qt::QueuedConnection);
    if (t < busyUntil_.load())
        if (QQuickWindow *w = win_.data())
            QMetaObject::invokeMethod(w, [w] { w->update(); }, Qt::QueuedConnection);
}

void PerfTrace::onPage() {
    if (win_)
        mark(QStringLiteral("page->") + win_->property("page").toString());
}

void PerfTrace::mark(const QString &name, int ms) {
    if (!file_)
        return;
    const double from = now();
    const double to = from + ms;
    busyUntil_.store(std::max(busyUntil_.load(), to));
    log(QStringLiteral("mark %1").arg(name));
    if (win_)
        win_->update();
    QTimer::singleShot(ms + 100, this, [this, name, from, to] { finish(name, from, to); });
}

void PerfTrace::shot(const QString &name) {
    const QString dir = qEnvironmentVariable("HXDL_PERF_SHOT_DIR");
    if (dir.isEmpty() || !win_)
        return;
    win_->grabWindow().save(dir + QLatin1Char('/') + name + QStringLiteral(".png"));
}

void PerfTrace::finish(const QString &name, double from, double to) {
    QVector<double> f;
    {
        QMutexLocker lock(&mutex_);
        for (double t : std::as_const(frames_))
            if (t >= from && t <= to)
                f << t;
    }
    // 第一个间隔从 mark 起算: 换页卡住主线程时第一帧来得晚
    double max = 0;
    int over20 = 0, over33 = 0;
    double prev = from;
    QStringList longs; // 超过 33 ms 的间隔: 结束时刻与长度, 用来对上同一时刻的曲库记录
    for (double t : std::as_const(f)) {
        const double gap = t - prev;
        prev = t;
        max = std::max(max, gap);
        over20 += gap > 20;
        over33 += gap > 33;
        if (gap > 33)
            longs << QStringLiteral("%1+%2").arg(t - gap, 0, 'f', 1).arg(gap, 0, 'f', 1);
    }
    log(QStringLiteral("window %1 frames=%2 first_ms=%3 max_ms=%4 over20=%5 over33=%6")
            .arg(name)
            .arg(qlonglong(f.size()))
            .arg(f.isEmpty() ? -1.0 : f.first() - from, 0, 'f', 1)
            .arg(max, 0, 'f', 1)
            .arg(over20)
            .arg(over33)
            + (longs.isEmpty() ? QString() : QStringLiteral(" long=") + longs.join(QLatin1Char(','))));
}

} // namespace hxdl
