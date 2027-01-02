// 写作页左下角的迷你播放器: 顶边进度, 封面与歌名, 时间与上一首 / 播放 / 下一首; 可展开回完整播放条或隐藏
import QtQuick
import QtQuick.Layouts
import HxUi as Hx

Item {
    id: mp
    signal expand()
    signal hide()
    implicitHeight: 104

    Rectangle { width: parent.width; height: 1; color: Hx.Theme.border }

    Hx.SeekBar {
        id: seek
        property real pending: 0
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: -9
        implicitHeight: 22
        duration: Math.max(1, player.duration)
        position: player.position
        step: 5000
        showTooltip: false
        onSeekRequested: ms => { pending = ms; if (!pressed) player.seek(ms); }
        onPressedChanged: if (!pressed) player.seek(pending)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 8
        anchors.topMargin: 14
        anchors.bottomMargin: 8
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Cover { source: player.cover; size: 40 }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                MarqueeText {
                    Layout.fillWidth: true
                    text: player.current >= 0 ? player.title : "没有在放"
                    color: Hx.Theme.foreground
                    font.pixelSize: 13
                    font.bold: true
                    running: titleHover.hovered
                    HoverHandler { id: titleHover }
                }
                Text {
                    Layout.fillWidth: true
                    text: player.artist
                    color: Hx.Theme.mutedForeground
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }
            }
            Hx.IconButton { size: 24; iconSize: 16; rotation: 180; iconName: "chevron-down"; tip: "展开成完整播放条"; onClicked: mp.expand() }
            Hx.IconButton { size: 24; iconSize: 12; iconName: "x"; tip: "隐藏播放器 (更多菜单里可恢复)"; onClicked: mp.hide() }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Text {
                Layout.fillWidth: true
                text: fmt(seek.shownPosition) + " / " + fmt(player.duration)
                color: Hx.Theme.textFaint
                font.pixelSize: 11
                font.features: { "tnum": 1 }
                function fmt(ms) {
                    if (ms <= 0 || isNaN(ms)) return "0:00";
                    const s = Math.floor(ms / 1000);
                    return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
                }
            }
            Hx.IconButton { size: 30; iconSize: 18; iconName: "skip-back"; tip: "上一首"; onClicked: player.prev() }
            Hx.IconButton {
                size: 34
                iconSize: 18
                kind: "filled"
                iconName: player.playing ? "pause" : "play"
                tip: player.playing ? "暂停" : "播放"
                onClicked: player.toggle()
            }
            Hx.IconButton { size: 30; iconSize: 18; iconName: "skip-forward"; tip: "下一首"; onClicked: player.next() }
        }
    }
}
