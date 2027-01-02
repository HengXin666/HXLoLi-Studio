// 圆角封面: 要等解码的才淡入, 缓存里已有的直接显示; 没有时显示音符
import QtQuick
import QtQuick.Layouts
import HxUi as Hx

Rectangle {
    id: c
    property alias source: img.source
    property int size: 40
    Layout.preferredWidth: size
    Layout.preferredHeight: size
    implicitWidth: size
    implicitHeight: size
    radius: size > 48 ? Hx.Theme.radiusLg : 6
    color: Hx.Theme.pressed
    // PreserveAspectCrop 的图不是方的才会画出边; 方图 (本地小封面) 不裁, 列表滚动时能合批
    clip: img.implicitWidth !== img.implicitHeight
    Image {
        id: img
        anchors.fill: parent
        fillMode: Image.PreserveAspectCrop
        sourceSize: Qt.size(c.size * 2, c.size * 2)
        asynchronous: true
        cache: true
        opacity: 0
        // 缓存命中时 status 在设 source 时就同步变成 Ready, 不经过 Loading, 这时不淡入;
        // 只有真等过解码 (这一格空着露过音符) 才在渲染线程上淡入
        property bool waited: false
        onStatusChanged: {
            fade.stop();
            if (status === Image.Loading) {
                waited = true;
                opacity = 0;
            } else if (status === Image.Ready && waited) {
                waited = false;
                fade.start();
            } else {
                waited = false;
                opacity = status === Image.Ready ? 1 : 0;
            }
        }
        OpacityAnimator { id: fade; target: img; from: 0; to: 1; duration: Hx.Theme.durBase }
    }
    // 没有封面时的音符: 图标是 Shape, 每个都要在主线程解析路径; 只在真缺图时异步建, 缓存命中的行一个都不建
    Loader {
        anchors.centerIn: parent
        active: img.status !== Image.Ready
        asynchronous: true
        sourceComponent: Hx.IconButton {
            size: c.size
            iconSize: Math.max(12, c.size / 2.4)
            enabled: false
            opacity: 0.45
            iconName: "music"
        }
    }
}
