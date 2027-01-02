// ~/.config/hxloli-studio/ 下 config.json 与 update.json 的读写
#pragma once

#include "output/output_identity.h"
#include "update/updater.h"
#include "window/overlay_hub.h"

#include <optional>

namespace hxdl {

struct PinnedPlacement {
    OutputIdentity output;
    Anchor9 anchor = Anchor9::Bottom;
    int marginX = 0;
    int marginY = 80;
    int width = 1000;
    int height = 172; // 含 32 px 控制条
};

struct OverlayConfig {
    int version = 1;
    std::optional<PinnedPlacement> pinned;
    bool overlayLayer = false; // 默认 Top 层
    bool locked = true;        // 锁定即点击穿透
    bool keepAspect = false;   // 拖边缩放时保持歌词区宽高比
    int quality = 1;           // 歌词清晰度: 0 省电 (画布 ×1, 与博客同大), 1 均衡 (≤×1.5), 2 清晰 (≤×3)
    quint16 port = 47821;      // 博客连接的 ws://127.0.0.1:<port>
    int maxFps = 24;           // 动画帧上限, 与博客 Worker 的 targetFps 相同
    bool shown = true;         // 桌面歌词显示与否 (托盘与浮层上的隐藏键)
    QString themeMode = QStringLiteral("system"); // 主窗口明暗: system 跟系统, light, dark
};

QString configPath();
OverlayConfig loadConfig();
// 清晰度档位对应的画布倍数上限
double canvasScaleCap(int quality);
// 先写临时文件再 rename
bool saveConfig(const OverlayConfig &cfg);

// 自更新的开关与上次检查时间, 在 update.json
UpdatePrefs loadUpdatePrefs();
bool saveUpdatePrefs(const UpdatePrefs &prefs);

} // namespace hxdl
