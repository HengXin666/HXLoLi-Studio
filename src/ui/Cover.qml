// 圆角封面: 加载完淡入, 没有时显示音符
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: c
    property alias source: img.source
    property int size: 40
    Layout.preferredWidth: size
    Layout.preferredHeight: size
    implicitWidth: size
    implicitHeight: size
    radius: size > 48 ? Theme.radiusMd : 6
    color: Theme.surface2
    clip: true
    Image {
        id: img
        anchors.fill: parent
        fillMode: Image.PreserveAspectCrop
        sourceSize: Qt.size(c.size * 2, c.size * 2)
        asynchronous: true
        cache: true
        opacity: status === Image.Ready ? 1 : 0
        // 在渲染线程上淡入, 列表滚动时不占主线程
        Behavior on opacity { OpacityAnimator { duration: Theme.durMed } }
    }
    IconButton {
        anchors.centerIn: parent
        visible: img.status !== Image.Ready
        size: c.size
        iconSize: Math.max(12, c.size / 2.4)
        enabled: false
        opacity: 0.45
        path: Theme.icon.note
    }
}
