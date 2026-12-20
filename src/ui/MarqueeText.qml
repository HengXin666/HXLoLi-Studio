// 放不下的文字来回滚动 (酷狗式): 只在 running 为真时动 (悬停, 或换歌后一小会), 平时静止加省略号, 不常驻动画
import QtQuick

Item {
    id: m
    property alias text: label.text
    property alias color: label.color
    property alias font: label.font
    property bool running: false
    readonly property real overflow: Math.max(0, label.implicitWidth - width)
    readonly property bool scrolling: overflow > 0 && running

    implicitHeight: label.implicitHeight
    // 不滚时文字已按宽度省略, 不必裁; 列表里的行因此能合批
    clip: scrolling

    Text {
        id: label
        textFormat: Text.PlainText
        width: m.scrolling ? implicitWidth : m.width
        elide: m.scrolling ? Text.ElideNone : Text.ElideRight
        anchors.verticalCenter: parent.verticalCenter
    }

    // 滚动动画只在要滚时才建, 列表里每行不常驻这几个对象
    Loader {
        active: m.scrolling
        sourceComponent: Item {
            SequentialAnimation {
                running: true
                loops: Animation.Infinite
                PauseAnimation { duration: 700 }
                NumberAnimation {
                    target: label; property: "x"; from: 0; to: -m.overflow
                    duration: Math.max(600, m.overflow * 28); easing.type: Easing.InOutSine
                }
                PauseAnimation { duration: 900 }
                NumberAnimation {
                    target: label; property: "x"; to: 0
                    duration: Math.max(400, m.overflow * 14); easing.type: Easing.InOutSine
                }
            }
        }
    }
    onScrollingChanged: if (!scrolling) label.x = 0
}
