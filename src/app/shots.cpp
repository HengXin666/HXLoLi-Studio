#include "app/shots.h"

#include <QCoreApplication>
#include <QDir>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>
#include <memory>

namespace hxdl {

namespace {

struct Shot {
    const char *mode;
    int page;
    const char *name;
};

constexpr Shot kShots[] = {
    {"dark", 0, "dark-library"},
    {"dark", 1, "dark-settings"},
    {"light", 0, "light-library"},
    {"light", 1, "light-settings"},
};

} // namespace

bool startShots(QQmlApplicationEngine *engine) {
    const QString dir = qEnvironmentVariable("HXDL_SHOT_DIR");
    if (dir.isEmpty() || !engine || engine->rootObjects().isEmpty())
        return false;
    QDir().mkpath(dir);
    auto *win = qobject_cast<QQuickWindow *>(engine->rootObjects().constFirst());
    QObject *theme = engine->singletonInstance<QObject *>("HxUi", "Theme");
    if (!win)
        return false;
    auto step = std::make_shared<int>(0);
    auto *timer = new QTimer(win);
    timer->setInterval(1500);
    // 每一步先定主题与页, 下一拍 (动画与异步建页都落定后) 再拍
    QObject::connect(timer, &QTimer::timeout, win, [=] {
        const int i = *step / 2;
        if (i >= int(std::size(kShots))) {
            timer->stop();
            QCoreApplication::exit(0);
            return;
        }
        const Shot &s = kShots[i];
        if (*step % 2 == 0) {
            if (theme)
                theme->setProperty("mode", QString::fromLatin1(s.mode));
            win->setProperty("page", s.page);
        } else {
            const QString path = dir + QLatin1Char('/') + QString::fromLatin1(s.name) + QStringLiteral(".png");
            const bool ok = win->grabWindow().save(path);
            qInfo("[shots] %s %s", qPrintable(path), ok ? "ok" : "FAILED");
        }
        ++*step;
    });
    timer->start();
    return true;
}

} // namespace hxdl
