// 曲目行 (酷狗式): 序号 | 封面 + 歌名 / 歌手 | 专辑或番剧 | 时长 | 歌词 | 来源; 右侧几列定宽, 不挤专辑
import QtQuick
import QtQuick.Layouts
import HxUi as Hx

Rectangle {
    id: row
    required property int index
    required property string title
    required property string artist
    required property string album
    required property bool local
    required property url cover
    required property int lyricCount
    required property bool isCurrent
    required property var duration
    signal activated()

    // 与表头共用的列宽
    readonly property int colIndex: 36
    readonly property int colTime: 56
    readonly property int colLyric: 76
    readonly property int colOrigin: 48

    height: 58
    radius: Hx.Theme.radiusLg
    color: isCurrent ? Hx.Theme.brandSoft : (hover.hovered ? Hx.Theme.hover : "transparent")
    // 行由 ListView 复用: 换成另一首时颜色直接到位, 不从上一首的高亮渐变过来
    property bool animate: true
    ListView.onPooled: animate = false
    ListView.onReused: animate = true
    Behavior on color { enabled: row.animate; ColorAnimation { duration: Hx.Theme.durFast } }

    function fmt(ms) {
        if (!ms || ms <= 0) return "";
        const s = Math.floor(ms / 1000);
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 14
        spacing: 12
        Item {
            Layout.preferredWidth: row.colIndex
            Layout.fillHeight: true
            Text {
                anchors.centerIn: parent
                visible: !row.isCurrent && !hover.hovered
                text: row.index + 1
                color: Hx.Theme.textFaint
                font.pixelSize: 12
            }
            // 当前这首: 播放时三根条跟着实时电平跳, 暂停时静止; 悬停: 播放键; 只在用到的那一行才建
            Loader {
                anchors.centerIn: parent
                active: row.isCurrent && !hover.hovered
                sourceComponent: NowPlaying {
                    playing: player.playing
                    // 只有当前行订阅电平, 其他行不随之重算
                    levels: playing ? player.meter.levels : []
                }
            }
            Loader {
                anchors.centerIn: parent
                active: hover.hovered
                sourceComponent: Hx.IconButton {
                    size: 28
                    iconSize: 18
                    active: true
                    iconName: row.isCurrent && player.playing ? "pause" : "play"
                    onClicked: row.isCurrent ? player.toggle() : row.activated()
                }
            }
        }
        Cover {
            source: row.cover // 本地歌是 80 px 的方形小封面
            size: 40
            scale: hover.hovered ? 1.06 : 1
            Behavior on scale { ScaleAnimator { duration: Hx.Theme.durFast; easing.type: Easing.OutCubic } }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 120
            spacing: 2
            MarqueeText {
                Layout.fillWidth: true
                text: row.title
                color: row.isCurrent ? Hx.Theme.brand : Hx.Theme.foreground
                font.pixelSize: 14
                running: hover.hovered
            }
            Text {
                Layout.fillWidth: true
                text: row.artist
                textFormat: Text.PlainText
                color: Hx.Theme.mutedForeground
                font.pixelSize: 12
                elide: Text.ElideRight
            }
        }
        Text {
            Layout.preferredWidth: Math.max(90, row.width * 0.24)
            text: row.album
            textFormat: Text.PlainText
            color: Hx.Theme.textFaint
            font.pixelSize: 12
            elide: Text.ElideRight
        }
        Text {
            Layout.preferredWidth: row.colTime
            horizontalAlignment: Text.AlignRight
            text: row.fmt(row.duration)
            color: Hx.Theme.textFaint
            font.pixelSize: 12
        }
        Item {
            Layout.preferredWidth: row.colLyric
            Layout.fillHeight: true
            Hx.Badge {
                anchors.centerIn: parent
                visible: row.lyricCount > 0
                text: row.lyricCount > 1 ? "ASS ×" + row.lyricCount : "ASS"
                tone: "brand"
            }
        }
        Item {
            Layout.preferredWidth: row.colOrigin
            Layout.fillHeight: true
            Hx.Badge {
                anchors.centerIn: parent
                text: row.local ? "本地" : "博客"
                tone: row.local ? "info" : "warning"
            }
        }
    }
    // 悬停用 HoverHandler: 子项 (播放键) 出现后也不会把整行的悬停抢走, 不会来回闪
    HoverHandler { id: hover }
    TapHandler {
        acceptedButtons: Qt.LeftButton
        onDoubleTapped: row.activated()
    }
}
