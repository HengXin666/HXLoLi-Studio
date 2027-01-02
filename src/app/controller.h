// 放置状态机: 钉住的屏在则把歌词框显示在原位, 不在则隐藏, 回来后再显示; 拖动/缩放/换屏后写盘
#pragma once

#include "app/config.h"
#include "window/overlay_hub.h"

#include <QObject>
#include <optional>

namespace hxdl {

class Controller : public QObject {
    Q_OBJECT
public:
    explicit Controller(OverlayConfig cfg, QObject *parent = nullptr);

    void start();
    const OverlayConfig &config() const { return cfg_; }
    QString currentConnector() const { return current_; }
    OverlayHub *hub() { return &hub_; }

    void setLocked(bool locked);
    void setOverlayLayer(bool on);
    void setQuality(int q);
    void setThemeMode(const QString &mode);
    // 换到另一块屏, 保留在屏内的相对位置, 写盘
    void moveTo(const QString &connector);
    void setShown(bool shown);
    void centerHorizontally();
    // 把框裁到当前歌词实际占的范围 (保持中心), 去掉多余的宽或高
    void fitToLyrics();
    void setKeepAspect(bool on);
    // 铺满主屏 / 回到原来的位置与大小
    void toggleFullscreen();

signals:
    void stateChanged();

private:
    void reconcile(const char *why);
    // 配置里的放置 (旧格式为九宫格锚点 + 边距) 换算成 s 上的全局矩形
    QRect boxFor(QScreen *s) const;
    void onChanging(const QRect &global);
    void onFinished(const QRect &global);
    void save(QScreen *home, const QRect &global);

    OverlayConfig cfg_;
    OverlayHub hub_;
    QString current_; // 主屏连接器, 隐藏时为空
    std::optional<QRect> beforeFullscreen_;
};

} // namespace hxdl
