// 设置与性能 (HX Page): 打开时才采样 (perf.active), 看实时与近 30 秒的 CPU, 内存与歌词渲染耗时; 下面是外观,
// 播放, 桌面歌词, 写作, 系统与更新的设置, 用 HX 的 SettingsGroup / SettingRow / ToggleSwitch / SegmentedControl
import QtQuick
import QtQuick.Layouts
import HxUi as Hx

Hx.Page {
    id: page
    title: "设置与性能"
    subtitle: "只在这一页打开时采样, 每秒一次, 保留近 30 秒. CPU 按占单核的百分比算"
    // 写作页的设置按钮跳到这里
    function showWriter() { page.scrollTo(writerGroup); }

    component Metric: Hx.StatTile {
        Layout.fillWidth: true
    }

    // 打开本页时统计一次缓存, 不常驻
    Connections {
        target: perf
        function onActiveChanged() { if (perf.active) cache.refresh() }
    }

    Hx.Section {
        title: "性能"
        RowLayout {
            Layout.fillWidth: true
            spacing: Hx.Theme.space3
            Hx.Card {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                title: "CPU (本进程)"
                RowLayout {
                    spacing: Hx.Theme.space5
                    Metric { caption: "当前"; value: perf.cpu.toFixed(1); unit: "%"; tint: Hx.Theme.brand }
                    Metric { caption: "30 秒平均"; value: perf.cpuAvg.toFixed(1); unit: "%" }
                }
                Sparkline { Layout.fillWidth: true; values: perf.cpuHistory; stroke: Hx.Theme.brand; maxValue: 20 }
            }
            Hx.Card {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                title: "歌词渲染 (每帧)"
                RowLayout {
                    spacing: Hx.Theme.space5
                    Metric { caption: "libass + 混合"; value: perf.blendMs.toFixed(2); unit: "ms"; tint: Hx.Theme.info }
                    Metric { caption: "裁剪缩放"; value: perf.composeMs.toFixed(2); unit: "ms" }
                    Metric { caption: "帧率"; value: perf.fps.toFixed(1) }
                }
                Sparkline { Layout.fillWidth: true; values: perf.frameHistory; stroke: Hx.Theme.info; maxValue: 8 }
            }
        }
        Hx.SettingsGroup {
            Layout.fillWidth: true
            title: "细节"
            Hx.KeyValueRow { key: "内存 (RSS)"; value: perf.rssMb.toFixed(0) + " MB" }
            Hx.KeyValueRow { key: "线程"; value: String(perf.threads) }
            Hx.KeyValueRow { key: "画布倍数"; value: "×" + perf.canvasScale.toFixed(2) }
            Hx.KeyValueRow { key: "歌词输出 (物理像素)"; value: String(perf.outSize) }
            Hx.KeyValueRow { key: "时钟平均偏差"; value: perf.driftMs.toFixed(1) + " ms" }
            Hx.KeyValueRow { key: "歌词来源"; value: String(perf.owner) }
            Hx.KeyValueRow { key: "桌面歌词"; value: String(app.lyricsPhase) }
            Hx.KeyValueRow { key: "所在屏幕"; value: app.overlayScreen || "-" }
        }
        Hx.SettingsGroup {
            Layout.fillWidth: true
            title: "本地缓存  ·  " + cache.human(cache.total) + (cache.busy ? "  ·  统计中…" : "")
            Repeater {
                model: cache.entries
                delegate: Hx.SettingRow {
                    id: ce
                    required property var modelData
                    title: modelData.name
                    text: modelData.hint
                    Text {
                        text: cache.human(ce.modelData.bytes) + "  ·  " + ce.modelData.files + " 个文件"
                        color: Hx.Theme.mutedForeground
                        font.pixelSize: Hx.Theme.fontSmall
                        font.features: { "tnum": 1 }
                    }
                    Hx.IconButton {
                        iconName: "trash-2"
                        tip: "清理" + ce.modelData.name
                        enabled: !cache.busy && ce.modelData.bytes > 0
                        onClicked: cache.clear(ce.modelData.key)
                    }
                }
            }
            Hx.SettingRow {
                title: "缓存目录"
                text: cache.root
                Hx.IconButton { iconName: "refresh-cw"; tip: "重新统计"; enabled: !cache.busy; onClicked: cache.refresh() }
            }
        }
    }

    Hx.Section {
        title: "设置"
        Hx.SettingsGroup {
            Layout.fillWidth: true
            title: "外观"
            Hx.SettingRow {
                title: "明暗"
                text: "跟随系统时随 Plasma 的配色切换"
                Hx.SegmentedControl {
                    size: "sm"
                    model: ["跟随系统", "浅色", "深色"]
                    currentIndex: ["system", "light", "dark"].indexOf(Hx.Theme.mode)
                    // 存进 config.json, 下次启动沿用
                    onActivated: i => {
                        app.themeMode = ["system", "light", "dark"][i];
                        Hx.Theme.mode = app.themeMode;
                    }
                }
            }
        }
        Hx.SettingsGroup {
            Layout.fillWidth: true
            title: "播放"
            Hx.SettingRow {
                title: "无损优先"
                text: "博客曲库里有网页版副本时也下载原文件 (更大)"
                Hx.ToggleSwitch { checked: player.lossless; onToggled: player.lossless = checked }
            }
            Hx.SettingRow {
                title: "歌词偏移"
                text: "歌词时间 = 播放位置 + 偏移; 浮窗上的 ‹ › 也改这里"
                Hx.IconButton { iconName: "minus"; tip: "-0.1 s"; onClicked: player.addLyricOffset(-100) }
                Text { text: (player.lyricOffset / 1000).toFixed(1) + " s"; color: Hx.Theme.foreground; font.pixelSize: Hx.Theme.fontSmall; font.features: { "tnum": 1 }; Layout.preferredWidth: 52; horizontalAlignment: Text.AlignHCenter }
                Hx.IconButton { iconName: "plus"; tip: "+0.1 s"; onClicked: player.addLyricOffset(100) }
                Hx.IconButton { iconName: "rotate-ccw"; tip: "清零"; onClicked: player.addLyricOffset(0) }
            }
        }
        Hx.SettingsGroup {
            Layout.fillWidth: true
            title: "桌面歌词"
            Hx.SettingRow {
                title: "显示桌面歌词"
                Hx.ToggleSwitch { checked: app.overlayShown; onToggled: app.overlayShown = checked }
            }
            Hx.SettingRow {
                title: "锁定 (点击穿透)"
                text: "锁定后只有浮窗上的锁按钮能点"
                Hx.ToggleSwitch { checked: app.locked; onToggled: app.locked = checked }
            }
            Hx.SettingRow {
                title: "歌词清晰度"
                text: ["画布与博客同大, CPU 最低; 浮窗很大时略糊", "浮窗变大时画布最多放大 1.5 倍", "最多放大 3 倍, 最锐利, CPU 约为省电的数倍"][app.renderQuality]
                Hx.SegmentedControl {
                    size: "sm"
                    model: ["省电", "均衡", "清晰"]
                    currentIndex: app.renderQuality
                    onActivated: i => app.renderQuality = i
                }
            }
            Hx.SettingRow {
                title: "盖住全屏窗口"
                text: "放到 Overlay 层, 全屏视频与游戏上也能看到"
                Hx.ToggleSwitch { checked: app.overlayLayer; onToggled: app.overlayLayer = checked }
            }
        }
        WriterSettings { id: writerGroup; Layout.fillWidth: true }
        Hx.SettingsGroup {
            Layout.fillWidth: true
            title: "系统"
            Hx.SettingRow {
                title: "登录后自动启动"
                text: "只开托盘与桌面歌词, 不弹主窗口"
                Hx.ToggleSwitch { checked: app.autostart; onToggled: app.autostart = checked }
            }
        }
        Hx.SettingsGroup {
            Layout.fillWidth: true
            title: "更新"
            Hx.SettingRow {
                visible: updater.supported
                title: "启动时检查更新"
                text: "一天最多查一次 GitHub Release"
                Hx.ToggleSwitch { checked: updater.autoCheck; onToggled: updater.autoCheck = checked }
            }
            Hx.SettingRow {
                visible: updater.supported
                title: "自动下载并安装"
                text: "关闭时只提示; 校验通过才替换, 旧版本留在同目录的 .old/, 重启后生效"
                Hx.ToggleSwitch { checked: updater.autoInstall; onToggled: updater.autoInstall = checked }
            }
            UpdateStatus { Layout.fillWidth: true }
        }
    }
}
