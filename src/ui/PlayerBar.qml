// 底部播放条: 顶边一整条进度 (横跨窗口, 好拖); 下面是 当前曲目 | 播放控制 | 歌词版本, 桌面歌词, 锁, 音量;
// 写作页里多一个收成迷你播放器的按钮
import QtQuick
import QtQuick.Layouts
import HxUi as Hx

Item {
    id: pb
    property bool collapsible: false
    signal collapse()
    implicitHeight: 92

    function fmt(ms) {
        if (ms <= 0 || isNaN(ms)) return "0:00";
        const s = Math.floor(ms / 1000);
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
    }

    // 进度以毫秒给 SeekBar; 拖动时只显示, 松开才跳 (键盘左右立即跳)
    Hx.SeekBar {
        id: seek
        property real pending: 0
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: -9   // 线压在播放条顶边, 上下各 9px 都能抓到
        implicitHeight: 22
        duration: Math.max(1, player.duration)
        position: player.position
        step: 5000
        buffered: player.buffering >= 0 ? [{ start: 0, end: player.buffering * duration }] : []
        formatTime: ms => pb.fmt(ms)
        onSeekRequested: ms => { pending = ms; if (!pressed) player.seek(ms); }
        onPressedChanged: if (!pressed) player.seek(pending)
    }

    RowLayout {
        anchors.fill: parent
        anchors.topMargin: 10
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        spacing: 18

        RowLayout {
            Layout.preferredWidth: 280
            spacing: 12
            // 不做常驻呼吸动画: 循环动画会让 QML 每个 vsync 重画整个窗口
            Cover { source: player.cover; size: 56 }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                MarqueeText {
                    id: title
                    Layout.fillWidth: true
                    text: player.title
                    color: Hx.Theme.foreground
                    font.pixelSize: 15
                    font.bold: true
                    // 悬停时滚; 换歌后先滚 10 秒让人看全
                    running: titleHover.hovered || fresh.running
                    HoverHandler { id: titleHover }
                    Timer { id: fresh; interval: 10000 }
                    onTextChanged: fresh.restart()
                }
                Text {
                    Layout.fillWidth: true
                    readonly property string note: player.status !== "" ? player.status
                                                 : app.lyricsPhase === "loading" ? "歌词加载中…"
                                                 : app.lyricsPhase === "error" ? "歌词加载失败" : ""
                    text: note !== "" ? note : player.artist
                    color: note !== "" ? Hx.Theme.warning : Hx.Theme.mutedForeground
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 10
                Hx.IconButton {
                    iconName: ["repeat", "repeat-1", "shuffle"][player.mode]
                    tip: ["列表循环", "单曲循环", "随机播放"][player.mode]
                    active: player.mode !== 0
                    onClicked: player.cycleMode()
                }
                Hx.IconButton { iconName: "skip-back"; tip: "上一首"; onClicked: player.prev() }
                Hx.IconButton {
                    size: 46
                    iconSize: 24
                    kind: "filled"
                    iconName: player.playing ? "pause" : "play"
                    tip: player.playing ? "暂停" : "播放"
                    onClicked: player.toggle()
                }
                Hx.IconButton { iconName: "skip-forward"; tip: "下一首"; onClicked: player.next() }
                Hx.IconButton {
                    iconName: "captions"
                    tip: player.lyricLabels.length > 1 ? "切换歌词: " + player.lyricLabels[player.lyricIndex] : "只有一份歌词"
                    enabled: player.lyricLabels.length > 1
                    onClicked: player.cycleLyric()
                }
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: pb.fmt(seek.shownPosition) + " / " + pb.fmt(player.duration)
                color: Hx.Theme.textFaint
                font.pixelSize: 11
                font.features: { "tnum": 1 }
            }
        }

        RowLayout {
            Layout.preferredWidth: 280
            spacing: 4
            Item { Layout.fillWidth: true }
            Hx.Badge {
                visible: player.lyricIndex >= 0
                text: player.lyricIndex >= 0 ? player.lyricLabels[player.lyricIndex] : ""
                tone: "neutral"
            }
            Hx.IconButton {
                iconName: "monitor"
                tip: app.overlayShown ? "隐藏桌面歌词" : "显示桌面歌词"
                active: app.overlayShown
                onClicked: app.overlayShown = !app.overlayShown
            }
            Hx.IconButton {
                iconName: "lock"
                tip: app.locked ? "桌面歌词已锁定, 点击解锁" : "锁定桌面歌词 (点击穿透)"
                active: app.locked
                enabled: app.overlayShown
                onClicked: app.locked = !app.locked
            }
            Hx.IconButton { iconName: "volume-2"; size: 30; iconSize: 18; tip: Math.round(player.volume * 100) + "%"; onClicked: player.volume = player.volume > 0 ? 0 : 0.8 }
            Hx.Slider {
                id: volume
                Layout.preferredWidth: 90
                from: 0
                to: 1
                value: player.volume
                onMoved: player.volume = volume.value
            }
            Hx.IconButton {
                visible: pb.collapsible
                Layout.leftMargin: 6
                iconName: "picture-in-picture-2"
                iconSize: 18
                tip: "收成左下角的迷你播放器"
                onClicked: pb.collapse()
            }
        }
    }
}
