#include "app/controller.h"

#include <QGuiApplication>
#include <QScreen>
#include <algorithm>
#include <cmath>

namespace hxdl {

namespace {

// 框完整放回屏内 (全局坐标)
QRect fitInside(QRect r, const QRect &screen) {
    r.setSize(r.size().boundedTo(screen.size()));
    r.moveLeft(std::clamp(r.left(), screen.left(), std::max(screen.left(), screen.right() + 1 - r.width())));
    r.moveTop(std::clamp(r.top(), screen.top(), std::max(screen.top(), screen.bottom() + 1 - r.height())));
    return r;
}

// 点所在或离它最近的屏
QScreen *screenNear(QPoint p) {
    if (QScreen *s = QGuiApplication::screenAt(p))
        return s;
    QScreen *best = nullptr;
    qint64 bestD = std::numeric_limits<qint64>::max();
    for (QScreen *s : QGuiApplication::screens()) {
        const QRect g = s->geometry();
        const int dx = std::max({g.left() - p.x(), 0, p.x() - g.right()});
        const int dy = std::max({g.top() - p.y(), 0, p.y() - g.bottom()});
        const qint64 d = qint64(dx) * dx + qint64(dy) * dy;
        if (d < bestD) {
            bestD = d;
            best = s;
        }
    }
    return best;
}

} // namespace

Controller::Controller(OverlayConfig cfg, QObject *parent) : QObject(parent), cfg_(std::move(cfg)) {
    hub_.setClickThrough(cfg_.locked);
    hub_.setKeepAspect(cfg_.keepAspect);
    hub_.setOverlayLayer(cfg_.overlayLayer);
    connect(&hub_, &OverlayHub::rectChanging, this, &Controller::onChanging);
    connect(&hub_, &OverlayHub::rectFinished, this, &Controller::onFinished);
    connect(&hub_, &OverlayHub::fitRequested, this, &Controller::fitToLyrics);
}

void Controller::start() {
    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this](QScreen *s) {
        qInfo("[ctl] screenAdded %s", qPrintable(s->name()));
        reconcile("screenAdded");
    });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this](QScreen *s) {
        qInfo("[ctl] screenRemoved %s", qPrintable(s->name()));
        if (s->name() == current_)
            current_.clear();
        // hub 先处理掉这块屏的 surface; 排队后再决定去留
        QMetaObject::invokeMethod(this, [this] { reconcile("screenRemoved"); }, Qt::QueuedConnection);
    });
    reconcile("start");
}

// 旧配置按九宫格锚点与边距存; 统一换算成相对屏左上角的矩形, 第一次挪动后按新格式 (锚左上) 写盘
QRect Controller::boxFor(QScreen *s) const {
    const QRect g = s->geometry();
    const QSize avail = g.size();
    const PinnedPlacement pin = cfg_.pinned.value_or(PinnedPlacement{});
    const QSize size = QSize(pin.width, pin.height).boundedTo(avail).expandedTo(OverlayHub::kMinSize);
    int x = pin.marginX;
    int y = pin.marginY;
    const Anchor9 a = pin.anchor;
    const bool left = a == Anchor9::TopLeft || a == Anchor9::Left || a == Anchor9::BottomLeft;
    const bool right = a == Anchor9::TopRight || a == Anchor9::Right || a == Anchor9::BottomRight;
    const bool top = a == Anchor9::TopLeft || a == Anchor9::Top || a == Anchor9::TopRight;
    const bool bottom = a == Anchor9::BottomLeft || a == Anchor9::Bottom || a == Anchor9::BottomRight;
    if (!left)
        x = right ? avail.width() - size.width() - pin.marginX : (avail.width() - size.width()) / 2;
    if (!top)
        y = bottom ? avail.height() - size.height() - pin.marginY : (avail.height() - size.height()) / 2;
    // 换了分辨率或缩放比后不让框跑出屏
    return fitInside(QRect(g.topLeft() + QPoint(x, y), size), g);
}

void Controller::reconcile(const char *why) {
    if (!cfg_.shown) {
        hub_.park();
        current_.clear();
        qInfo("[ctl] reconcile(%s): hidden by user", why);
        emit stateChanged();
        return;
    }
    int score = 0;
    QScreen *target = cfg_.pinned ? findScreen(cfg_.pinned->output, &score) : QGuiApplication::primaryScreen();
    qInfo("[ctl] reconcile(%s): pinned=%s target=%s score=%d", why,
          cfg_.pinned ? qPrintable(cfg_.pinned->output.connector) : "(none, primary)",
          target ? qPrintable(target->name()) : "(absent)", cfg_.pinned ? score : -1);
    if (!target) {
        hub_.park();
        current_.clear();
        emit stateChanged();
        return;
    }
    if (target->name() == current_ && hub_.isVisible())
        return;
    beforeFullscreen_.reset();
    hub_.setFullscreenState(false);
    hub_.show(target, boxFor(target));
    current_ = target->name();
    emit stateChanged();
}

// 拖动中: 框可以伸到别的屏上 (那块屏的 surface 跟着画), 只保证中心还在某块屏附近
void Controller::onChanging(const QRect &global) {
    QRect r = global;
    if (QScreen *s = screenNear(r.center()); s && !s->geometry().contains(r.center())) {
        const QRect g = s->geometry();
        QPoint c = r.center();
        c.setX(std::clamp(c.x(), g.left(), g.right()));
        c.setY(std::clamp(c.y(), g.top(), g.bottom()));
        r.moveCenter(c);
    }
    hub_.setBox(r);
}

// 松手: 框中心所在的屏成为主屏, 框放回这块屏内, 写盘; surface 不重建
void Controller::onFinished(const QRect &global) {
    QScreen *home = screenNear(global.center());
    if (!home)
        return;
    const QRect r = beforeFullscreen_ ? global : fitInside(global, home->geometry());
    if (home->name() != current_) {
        qInfo("[ctl] moved to %s", qPrintable(home->name()));
        beforeFullscreen_.reset();
        hub_.setFullscreenState(false);
    }
    hub_.show(home, r);
    current_ = home->name();
    save(home, r);
    emit stateChanged();
}

void Controller::save(QScreen *home, const QRect &global) {
    if (beforeFullscreen_)
        return; // 铺满屏幕是临时状态, 不写盘
    PinnedPlacement pin = cfg_.pinned.value_or(PinnedPlacement{});
    pin.output = identityOf(home);
    pin.anchor = Anchor9::TopLeft;
    const QPoint local = global.topLeft() - home->geometry().topLeft();
    pin.marginX = local.x();
    pin.marginY = local.y();
    pin.width = global.width();
    pin.height = global.height();
    cfg_.pinned = pin;
    saveConfig(cfg_);
    qInfo("[ctl] box %s %d,%d %dx%d saved", qPrintable(home->name()), local.x(), local.y(), global.width(),
          global.height());
}

void Controller::setLocked(bool locked) {
    cfg_.locked = locked;
    hub_.setClickThrough(locked);
    saveConfig(cfg_);
    emit stateChanged();
}

void Controller::setOverlayLayer(bool on) {
    cfg_.overlayLayer = on;
    hub_.setOverlayLayer(on);
    saveConfig(cfg_);
    emit stateChanged();
}

void Controller::setQuality(int q) {
    cfg_.quality = std::clamp(q, 0, 2);
    saveConfig(cfg_);
}

void Controller::setThemeMode(const QString &mode) {
    const QString m = mode == QLatin1String("light") || mode == QLatin1String("dark") ? mode : QStringLiteral("system");
    if (m == cfg_.themeMode)
        return;
    cfg_.themeMode = m;
    saveConfig(cfg_);
}

void Controller::moveTo(const QString &connector) {
    QScreen *to = screenByConnector(connector);
    QScreen *from = hub_.home();
    if (!to || to == from)
        return;
    // 保持在屏内的相对位置
    QRect r = hub_.box();
    if (from) {
        const QRect fg = from->geometry();
        const QRect tg = to->geometry();
        const double fx = fg.width() > r.width() ? double(r.x() - fg.x()) / (fg.width() - r.width()) : 0;
        const double fy = fg.height() > r.height() ? double(r.y() - fg.y()) / (fg.height() - r.height()) : 0;
        r.setSize(r.size().boundedTo(tg.size()));
        r.moveTopLeft(tg.topLeft() + QPoint(int(fx * (tg.width() - r.width())), int(fy * (tg.height() - r.height()))));
    }
    beforeFullscreen_.reset();
    hub_.setFullscreenState(false);
    onFinished(fitInside(r, to->geometry()));
}

void Controller::setShown(bool shown) {
    if (shown == cfg_.shown)
        return;
    cfg_.shown = shown;
    saveConfig(cfg_);
    current_.clear();
    reconcile(shown ? "show" : "hide");
}

void Controller::centerHorizontally() {
    QScreen *home = hub_.home();
    if (!home || beforeFullscreen_)
        return;
    QRect r = hub_.box();
    r.moveLeft(home->geometry().x() + (home->geometry().width() - r.width()) / 2);
    hub_.setBox(r);
    save(home, r);
}

void Controller::setKeepAspect(bool on) {
    cfg_.keepAspect = on;
    hub_.setKeepAspect(on);
    saveConfig(cfg_);
}

void Controller::fitToLyrics() {
    QScreen *home = hub_.home();
    const QRectF d = hub_.drawn();
    if (!home || beforeFullscreen_ || d.isEmpty())
        return;
    // 歌词范围换到全局, 上面再留出控制条
    const QRect b = hub_.box();
    const QRectF g = d.translated(b.x(), b.y() + OverlayHub::kBarHeight);
    QRect r = g.toAlignedRect().adjusted(-4, -OverlayHub::kBarHeight - 4, 4, 4);
    if (r.width() < OverlayHub::kMinSize.width())
        r.adjust(-(OverlayHub::kMinSize.width() - r.width()) / 2, 0, (OverlayHub::kMinSize.width() - r.width() + 1) / 2,
                 0);
    if (r.height() < OverlayHub::kMinSize.height())
        r.setHeight(OverlayHub::kMinSize.height());
    r = fitInside(r, home->geometry());
    hub_.setBox(r);
    save(home, r);
}

void Controller::toggleFullscreen() {
    QScreen *home = hub_.home();
    if (!home)
        return;
    if (beforeFullscreen_) {
        const QRect back = *beforeFullscreen_;
        beforeFullscreen_.reset();
        hub_.setFullscreenState(false);
        hub_.setBox(back);
        save(home, back);
        return;
    }
    beforeFullscreen_ = hub_.box();
    hub_.setFullscreenState(true);
    hub_.setBox(home->geometry());
}

} // namespace hxdl
