// 性能记录 (环境变量 HXDL_PERF_LOG=<文件>): 启动到首帧, 曲库发布的同步耗时, 换页与滚动之后的帧间隔; 没设时什么都不做
#pragma once

#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QVector>
#include <atomic>
#include <memory>

class QFile;
class QQuickWindow;

namespace hxdl {

class Library;

class PerfTrace : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled CONSTANT)
    // HXDL_PERF_SCRIPT=1: 主窗口在曲库发布后跑固定的换页与滚动脚本, 跑完退出
    Q_PROPERTY(bool scripted READ scripted CONSTANT)
public:
    static PerfTrace *instance();
    ~PerfTrace() override;

    bool enabled() const { return bool(file_); }
    bool scripted() const { return scripted_; }
    void log(const QString &line);

    // 曲库发布: begin 先于其它连接接上, end 最后接上, 两者之间就是曲目模型, 过滤排序与分组的全部同步处理
    void watchLibraryBegin(const Library *lib);
    void watchLibraryEnd(const Library *lib);
    // 记首帧, 每次 page 变化记一个窗口
    void attach(QQuickWindow *win);
    // 记下接下来 ms 毫秒的帧: 帧数, 最大间隔, 超过 20 / 33 ms 的间隔数; 窗口内每帧都请求重画, 空闲不算卡顿
    Q_INVOKABLE void mark(const QString &name, int ms = 1500);
    // 设了 HXDL_PERF_SHOT_DIR 时把主窗口存成 <dir>/<name>.png, 看界面改动用
    Q_INVOKABLE void shot(const QString &name);

private slots:
    void onPage();

private:
    PerfTrace();
    double now() const;
    void onFrame();
    void finish(const QString &name, double from, double to);

    std::unique_ptr<QFile> file_;
    bool scripted_ = false;
    double startMs_ = 0;
    double publishFrom_ = 0;
    QPointer<QQuickWindow> win_;
    QMutex mutex_; // frames_ 由渲染线程写
    QVector<double> frames_;
    bool firstFrame_ = false;
    std::atomic<double> busyUntil_{0};
};

} // namespace hxdl
