// 细进度条: 悬停变粗并显示把手, 拖动时只在松开后提交 (moved)
import QtQuick
import QtQuick.Controls.Basic
import HxUi as Hx

Slider {
    id: s
    property color fill: Hx.Theme.brand
    property real buffer: -1   // 0..1 时显示下载进度
    implicitHeight: 18
    padding: 0

    background: Item {
        x: s.leftPadding
        width: s.availableWidth
        height: s.height
        Rectangle {
            id: track
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: s.hovered || s.pressed ? 6 : 4
            radius: height / 2
            color: Hx.Theme.pressed
            Behavior on height { NumberAnimation { duration: 100 } }
            Rectangle {
                visible: s.buffer >= 0
                width: parent.width * Math.max(0, s.buffer)
                height: parent.height
                radius: parent.radius
                color: Hx.Theme.borderStrong
            }
            Rectangle {
                width: s.visualPosition * parent.width
                height: parent.height
                radius: parent.radius
                color: s.fill
            }
        }
    }

    handle: Rectangle {
        x: s.leftPadding + s.visualPosition * (s.availableWidth - width)
        y: (s.height - height) / 2
        width: 14
        height: 14
        radius: 7
        color: "white"
        visible: s.hovered || s.pressed
    }
}
