// 命令行: --list-outputs, --pin 及其参数
#pragma once

#include "app/config.h"

#include <QByteArray>
#include <QStringList>

namespace hxdl {

struct CliOptions {
    bool listOutputs = false;
    QString pinConnector; // 空表示不改钉住的输出
    std::optional<Anchor9> anchor;
    std::optional<QPoint> margin;
    std::optional<QSize> size;
    std::optional<bool> overlayLayer;
    std::optional<bool> locked;
    std::optional<int> port;
    std::optional<int> maxFps;
    bool noTray = false;
    bool startHidden = false; // 只开托盘与浮层, 不开播放器窗口 (开机自启用)
    // 已有实例时交给它: show / toggle / next / prev / play <序号> / seek <毫秒> / write <JSON> /
    // lyrics on|off|toggle / lyrics?
    QByteArray command = "show";
    bool exitAfterPin = false;
};

// 解析失败时打印错误并返回 nullopt
std::optional<CliOptions> parseCli(const QStringList &args);
void printOutputs();
// 把 --pin 等参数合并进配置; 连接器不存在返回 false
bool applyCli(const CliOptions &cli, OverlayConfig &cfg);

} // namespace hxdl
