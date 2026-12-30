#include "app/cli.h"

#include "app/app_names.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <cstdio>
#include <tuple>

namespace hxdl {

namespace {

std::optional<QPoint> parsePair(const QString &s) {
    const auto parts = s.split(QLatin1Char(','));
    if (parts.size() != 2)
        return std::nullopt;
    bool okA = false;
    bool okB = false;
    const int a = parts[0].trimmed().toInt(&okA);
    const int b = parts[1].trimmed().toInt(&okB);
    if (!okA || !okB)
        return std::nullopt;
    return QPoint(a, b);
}

void fail(const QString &msg) {
    std::fprintf(stderr, "%s: %s\n", qPrintable(kAppId), qPrintable(msg));
}

} // namespace

std::optional<CliOptions> parseCli(const QStringList &args) {
    QCommandLineParser p;
    p.setApplicationDescription(kDisplayName + QStringLiteral(": 博客写作, 播放器与桌面歌词浮层"));
    p.addHelpOption();
    p.addVersionOption();
    const QCommandLineOption list(QStringLiteral("list-outputs"), QStringLiteral("列出显示器及其身份后退出"));
    const QCommandLineOption pin(QStringLiteral("pin"), QStringLiteral("钉到该连接器的显示器并写入配置"),
                                 QStringLiteral("connector"));
    const QCommandLineOption anchor(QStringLiteral("anchor"),
                                    QStringLiteral("top-left|top|top-right|left|center|right|bottom-left|bottom|"
                                                   "bottom-right"),
                                    QStringLiteral("anchor"));
    const QCommandLineOption margin(QStringLiteral("margin"), QStringLiteral("距锚边的逻辑像素 x,y"),
                                    QStringLiteral("x,y"));
    const QCommandLineOption size(QStringLiteral("size"), QStringLiteral("浮层逻辑尺寸 w,h"), QStringLiteral("w,h"));
    const QCommandLineOption layer(QStringLiteral("layer"), QStringLiteral("top|overlay"), QStringLiteral("layer"));
    const QCommandLineOption unlock(QStringLiteral("unlocked"), QStringLiteral("启动时不穿透点击"));
    const QCommandLineOption noTray(QStringLiteral("no-tray"), QStringLiteral("不显示托盘图标"));
    const QCommandLineOption hidden(QStringLiteral("hidden"), QStringLiteral("启动时不打开播放器窗口"));
    const QCommandLineOption toggle(QStringLiteral("toggle"), QStringLiteral("让运行中的实例播放/暂停"));
    const QCommandLineOption next(QStringLiteral("next"), QStringLiteral("让运行中的实例放下一首"));
    const QCommandLineOption prev(QStringLiteral("prev"), QStringLiteral("让运行中的实例放上一首"));
    const QCommandLineOption play(QStringLiteral("play"), QStringLiteral("让运行中的实例放曲库第 n 首 (0 起)"),
                                  QStringLiteral("n"));
    const QCommandLineOption seek(QStringLiteral("seek"), QStringLiteral("让运行中的实例跳到该毫秒"),
                                  QStringLiteral("ms"));
    // 桌面歌词浮层: 交给运行中的实例, 打印之后的状态 (on 或 off)
    const QCommandLineOption lyricsOn(QStringLiteral("lyrics-on"), QStringLiteral("让运行中的实例显示桌面歌词"));
    const QCommandLineOption lyricsOff(QStringLiteral("lyrics-off"), QStringLiteral("让运行中的实例隐藏桌面歌词"));
    const QCommandLineOption lyricsToggle(QStringLiteral("lyrics-toggle"),
                                          QStringLiteral("让运行中的实例切换桌面歌词的显示"));
    const QCommandLineOption lyricsState(QStringLiteral("lyrics-state"),
                                         QStringLiteral("打印桌面歌词是否显示 (on/off)"));
    const QCommandLineOption pinOnly(QStringLiteral("pin-only"), QStringLiteral("写完配置就退出"));
    const QCommandLineOption port(QStringLiteral("port"), QStringLiteral("WebSocket 端口 (默认 47821)"),
                                  QStringLiteral("port"));
    const QCommandLineOption fps(QStringLiteral("fps"), QStringLiteral("动画帧上限 (默认 24, 同博客)"),
                                 QStringLiteral("fps"));
    // 写作: 交给运行中的实例 (没有就启动), 主窗口切到写作页
    const QCommandLineOption write(QStringLiteral("write"), QStringLiteral("打开写作页"));
    const QCommandLineOption fresh(QStringLiteral("new"), QStringLiteral("在写作页新建 (daily, article 或类型名)"),
                                   QStringLiteral("kind"));
    const QCommandLineOption title(QStringLiteral("title"), QStringLiteral("配合 --new 给出标题"),
                                   QStringLiteral("title"));
    const QCommandLineOption open(QStringLiteral("open"), QStringLiteral("在写作页打开相对博客仓库的文件"),
                                  QStringLiteral("file"));
    p.addOptions({list,    pin,  anchor, margin, size,  layer,    unlock,    noTray,       hidden,
                  toggle,  next, prev,   play,   seek,  lyricsOn, lyricsOff, lyricsToggle, lyricsState,
                  pinOnly, port, fps,    write,  fresh, title,    open});
    p.process(args);

    CliOptions o;
    o.listOutputs = p.isSet(list);
    o.pinConnector = p.value(pin);
    o.noTray = p.isSet(noTray);
    o.startHidden = p.isSet(hidden);
    if (p.isSet(toggle))
        o.command = "toggle";
    else if (p.isSet(next))
        o.command = "next";
    else if (p.isSet(prev))
        o.command = "prev";
    else if (p.isSet(play))
        o.command = "play " + p.value(play).toUtf8();
    else if (p.isSet(seek))
        o.command = "seek " + p.value(seek).toUtf8();
    else if (p.isSet(lyricsOn))
        o.command = "lyrics on";
    else if (p.isSet(lyricsOff))
        o.command = "lyrics off";
    else if (p.isSet(lyricsToggle))
        o.command = "lyrics toggle";
    else if (p.isSet(lyricsState))
        o.command = "lyrics?";
    else if (p.isSet(write) || p.isSet(fresh) || p.isSet(open)) {
        QJsonObject w;
        if (p.isSet(fresh))
            w = {{QStringLiteral("new"), p.value(fresh)}, {QStringLiteral("title"), p.value(title)}};
        else if (p.isSet(open))
            w = {{QStringLiteral("open"), p.value(open)}};
        o.command = "write " + QJsonDocument(w).toJson(QJsonDocument::Compact);
    }
    o.exitAfterPin = p.isSet(pinOnly);
    if (p.isSet(unlock))
        o.locked = false;
    for (const auto &[opt, out, lo, hi] : {std::tuple{&port, &o.port, 1, 65535}, std::tuple{&fps, &o.maxFps, 1, 120}}) {
        if (!p.isSet(*opt))
            continue;
        bool ok = false;
        const int v = p.value(*opt).toInt(&ok);
        if (!ok || v < lo || v > hi) {
            fail(QStringLiteral("--%1 wants %2..%3").arg(opt->names().first()).arg(lo).arg(hi));
            return std::nullopt;
        }
        *out = v;
    }
    if (p.isSet(anchor)) {
        o.anchor = parseAnchor(p.value(anchor));
        if (!o.anchor) {
            fail(QStringLiteral("unknown anchor ") + p.value(anchor));
            return std::nullopt;
        }
    }
    if (p.isSet(margin)) {
        o.margin = parsePair(p.value(margin));
        if (!o.margin) {
            fail(QStringLiteral("--margin wants x,y"));
            return std::nullopt;
        }
    }
    if (p.isSet(size)) {
        const auto s = parsePair(p.value(size));
        if (!s || s->x() <= 0 || s->y() <= 0) {
            fail(QStringLiteral("--size wants w,h"));
            return std::nullopt;
        }
        o.size = QSize(s->x(), s->y());
    }
    if (p.isSet(layer)) {
        const QString v = p.value(layer);
        if (v != QLatin1String("top") && v != QLatin1String("overlay")) {
            fail(QStringLiteral("--layer wants top or overlay"));
            return std::nullopt;
        }
        o.overlayLayer = v == QLatin1String("overlay");
    }
    return o;
}

void printOutputs() {
    const QScreen *primary = QGuiApplication::primaryScreen();
    for (QScreen *s : QGuiApplication::screens()) {
        const OutputIdentity id = identityOf(s);
        const QRect g = s->geometry();
        std::printf("%s%s\n  make=%s model=%s serial=%s\n  edidHash=%s\n  geometry=%d,%d %dx%d dpr=%.3f\n",
                    qPrintable(id.connector), s == primary ? " (primary)" : "", qPrintable(id.make),
                    qPrintable(id.model), qPrintable(id.serial.isEmpty() ? QStringLiteral("-") : id.serial),
                    qPrintable(id.edidHash.isEmpty() ? QStringLiteral("(no edid)") : id.edidHash), g.x(), g.y(),
                    g.width(), g.height(), s->devicePixelRatio());
    }
}

bool applyCli(const CliOptions &cli, OverlayConfig &cfg) {
    if (!cli.pinConnector.isEmpty()) {
        QScreen *s = screenByConnector(cli.pinConnector);
        if (!s) {
            fail(QStringLiteral("no output named ") + cli.pinConnector + QStringLiteral(", see --list-outputs"));
            return false;
        }
        PinnedPlacement pin = cfg.pinned.value_or(PinnedPlacement{});
        pin.output = identityOf(s);
        cfg.pinned = pin;
    }
    const bool touchesPlacement = cli.anchor || cli.margin || cli.size;
    if (touchesPlacement && !cfg.pinned) {
        fail(QStringLiteral("--anchor/--margin/--size need --pin the first time"));
        return false;
    }
    if (cli.anchor)
        cfg.pinned->anchor = *cli.anchor;
    if (cli.margin) {
        cfg.pinned->marginX = cli.margin->x();
        cfg.pinned->marginY = cli.margin->y();
    }
    if (cli.size) {
        cfg.pinned->width = cli.size->width();
        cfg.pinned->height = cli.size->height();
    }
    if (cli.overlayLayer)
        cfg.overlayLayer = *cli.overlayLayer;
    if (cli.locked)
        cfg.locked = *cli.locked;
    if (cli.port)
        cfg.port = quint16(*cli.port);
    if (cli.maxFps)
        cfg.maxFps = *cli.maxFps;
    return true;
}

} // namespace hxdl
