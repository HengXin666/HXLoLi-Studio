// 入口: 解析命令行, 读配置, 已有实例时把命令 (含写作的 --write/--new/--open) 交给它, 否则启动主窗口, 浮层与托盘
#include "app/app.h"
#include "app/app_names.h"
#include "app/cli.h"
#include "app/migrate.h"

#include <HxUi/HxUi.h>
#include <QApplication>
#include <QCoreApplication>
#include <QIcon>
#include <QQuickStyle>
#include <QByteArrayList>
#include <cstdio>

namespace {

// 输入法 (同 HX-UI-Qt 0.26 画廊的 imenv): Wayland 会话里平台固定为 wayland (设成 xcb 也改回, 绝不走 X11),
// 输入法先用合成器的 text-input, 再是用户要的模块, 最后是 AppImage 自带的 fcitx5 插件; 已写了 wayland 就不动.
// QT_IM_MODULES 要 Qt 6.7+, 本程序要 6.10. offscreen 等其它平台不动
void preferWaylandInput() {
    const bool waylandSession =
        !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY") || qgetenv("XDG_SESSION_TYPE") == "wayland";
    if (!waylandSession)
        return;
    const QByteArray qpa = qgetenv("QT_QPA_PLATFORM").trimmed();
    if (qpa.isEmpty() || qpa.startsWith("xcb"))
        qputenv("QT_QPA_PLATFORM", "wayland");
    else if (!qpa.startsWith("wayland"))
        return;
    QByteArrayList already = qgetenv("QT_IM_MODULES").split(';');
    already.removeAll(QByteArray());
    if (already.contains("wayland"))
        return;
    QByteArrayList list{"wayland"};
    for (const QByteArray &m : already + QByteArrayList{qgetenv("QT_IM_MODULE").trimmed(), "fcitx"})
        if (!m.isEmpty() && !list.contains(m))
            list << m;
    qputenv("QT_IM_MODULES", list.join(';'));
}

} // namespace

int main(int argc, char *argv[]) {
    // nohup 启动时 stderr 不是终端, Qt 默认会把日志转给 journald
    if (!qEnvironmentVariableIsSet("QT_FORCE_STDERR_LOGGING"))
        qputenv("QT_FORCE_STDERR_LOGGING", "1");
    qSetMessagePattern(QStringLiteral("%{time hh:mm:ss.zzz} %{message}"));
    // 遥控命令 (--toggle/--next/--prev/--play/--seek/--lyrics-*) 只连本地套接字, 不需要图形会话:
    // 从快捷键脚本, tty, ssh 或灵动岛里也能用; --lyrics-* 打印之后的状态 on 或 off
    for (int i = 1; i < argc; ++i) {
        const QByteArray a(argv[i]);
        if (a == "--toggle" || a == "--next" || a == "--prev" || a.startsWith("--play") || a.startsWith("--seek") ||
            a.startsWith("--lyrics-")) {
            QCoreApplication core(argc, argv);
            QCoreApplication::setApplicationName(hxdl::kAppId);
            const auto cli = hxdl::parseCli(QCoreApplication::arguments());
            if (!cli)
                return 2;
            const bool lyrics = cli->command.startsWith("lyrics");
            const auto reply = hxdl::App::handOffToRunning(cli->command, lyrics ? 1000 : 0);
            if (!reply) {
                std::fprintf(stderr, "%s: no running instance\n", qPrintable(hxdl::kAppId));
                return 1;
            }
            if (lyrics)
                std::printf("%s\n", reply->constData());
            return 0;
        }
    }
    // 写作页的 WebEngineView 要在建 QApplication 之前打开共享 GL 上下文 (同 QtWebEngineQuick::initialize);
    // QtWebEngine 本身由 QML 在写作页第一次打开时才加载
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    // 字形缓存一开始就建成整张: OpenGL 下缓存每长一次, Qt 都整张重传 (实测一次约 37 ms), 滚到新的中日文歌名或换页就卡一帧;
    // 整张建好后新字形只写进去. 代价是窗口第一次出来时多花约 2 秒建缓存. 用户自己设了就不动
    if (!qEnvironmentVariableIsSet("QSG_PREFER_FULLSIZE_GLYPHCACHE_TEXTURES"))
        qputenv("QSG_PREFER_FULLSIZE_GLYPHCACHE_TEXTURES", "1");
    // 主窗口是 HX AppWindow: 侧栏玻璃要带透明通道的默认表面格式, 须在建第一个窗口之前设
    hxui::prepareTranslucency();
    preferWaylandInput();
    QApplication app(argc, argv);
    QApplication::setApplicationName(hxdl::kAppId);
    QApplication::setApplicationDisplayName(hxdl::kDisplayName);
    QApplication::setApplicationVersion(QStringLiteral(PROJECT_VERSION));
    QApplication::setDesktopFileName(hxdl::kAppId);
    QApplication::setWindowIcon(QIcon(hxdl::kAppIcon));
    QApplication::setQuitOnLastWindowClosed(false);
    // 界面字体取 HX-UI 字体栈里第一个已装的, 加全部 CJK 与符号回退; QML, 托盘菜单与写作网页的界面文字都用它
    hxui::init(app);
    // 主窗口自己画全部控件, 不跟系统 (Breeze) 风格走
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    const auto cli = hxdl::parseCli(QApplication::arguments());
    if (!cli)
        return 2;
    if (cli->listOutputs) {
        hxdl::printOutputs();
        return 0;
    }

    hxdl::migrateLegacyDirs();
    hxdl::OverlayConfig cfg = hxdl::loadConfig();
    const bool changed = !cli->pinConnector.isEmpty() || cli->anchor || cli->margin || cli->size || cli->overlayLayer ||
                         cli->locked || cli->port || cli->maxFps;
    if (!hxdl::applyCli(*cli, cfg))
        return 2;
    if (changed) {
        if (!hxdl::saveConfig(cfg)) {
            std::fprintf(stderr, "%s: cannot write %s\n", qPrintable(hxdl::kAppId), qPrintable(hxdl::configPath()));
            return 1;
        }
        qInfo("[app] config saved to %s", qPrintable(hxdl::configPath()));
    }
    if (cli->exitAfterPin)
        return 0;
    if (hxdl::App::handOffToRunning(cli->command)) {
        qInfo("[app] already running, sent '%s'", cli->command.constData());
        return 0;
    }
    const bool write = cli->command.startsWith("write");
    if (cli->command != "show" && !write)
        return 1; // 遥控命令却没有实例在跑

    hxdl::migrateLegacyAutostart();
    hxdl::App hub({cfg, !cli->noTray, cli->startHidden});
    hub.start();
    if (write)
        hub.runCommand(cli->command);
    return app.exec();
}
