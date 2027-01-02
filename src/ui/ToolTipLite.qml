// 简单的悬停提示: 延迟出现, 画在父项上方
import QtQuick
import HxUi as Hx

Rectangle {
    id: tip
    property alias text: label.text
    property bool shown: false

    visible: opacity > 0
    opacity: 0
    z: 100
    radius: 6
    color: "#2a2530"
    border.color: Hx.Theme.border
    width: label.implicitWidth + 16
    height: label.implicitHeight + 8
    x: (parent.width - width) / 2
    y: -height - 6

    Text {
        id: label
        anchors.centerIn: parent
        color: Hx.Theme.foreground
        font.pixelSize: 12
    }

    states: State { when: tip.shown; PropertyChanges { tip.opacity: 1 } }
    transitions: Transition {
        SequentialAnimation {
            PauseAnimation { duration: tip.shown ? 450 : 0 }
            NumberAnimation { property: "opacity"; duration: 120 }
        }
    }
}
