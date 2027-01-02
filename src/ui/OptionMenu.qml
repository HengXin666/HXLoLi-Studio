// 选项下拉 (排序, 新建类型), 写作页的 "更多" 与文件树的右键菜单: 自绘深色圆角浮层, 当前项粉色带勾, 悬停高亮; 替掉 Basic 风格的白底 Menu
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import HxUi as Hx

Popup {
    id: menu
    property var options: []
    property int current: 0         // -1 表示没有当前项 (右键菜单)
    property int dangerIndex: -1     // 危险操作 (删除) 用红字
    property var checks: []          // 开关项: 为真的带勾
    property var hints: []           // 右侧的淡色说明 (快捷键)
    signal picked(int index)

    padding: 6
    width: 168
    // 不透明底 + 一圈阴影, 浮在列表上方不透出下面的歌
    background: Item {
        Rectangle {
            anchors.fill: parent
            anchors.margins: -1
            anchors.topMargin: 2
            anchors.bottomMargin: -5
            radius: Hx.Theme.radiusLg + 2
            color: Qt.rgba(0, 0, 0, 0.45)
        }
        Rectangle {
            anchors.fill: parent
            radius: Hx.Theme.radiusLg
            color: Hx.Theme.popover
            border.color: Hx.Theme.borderStrong
        }
    }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Hx.Theme.durFast }
        NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: Hx.Theme.durFast; easing.type: Easing.OutCubic }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Hx.Theme.durFast } }

    contentItem: ColumnLayout {
        spacing: 2
        Repeater {
            model: menu.options
            delegate: Rectangle {
                id: item
                required property string modelData
                required property int index
                readonly property bool on: index === menu.current
                readonly property bool checked: on || !!menu.checks[index]
                Layout.fillWidth: true
                implicitHeight: 34
                radius: 8
                color: area.containsMouse ? Hx.Theme.popoverHover : item.on ? Hx.Theme.pressed : Hx.Theme.popover
                Behavior on color { ColorAnimation { duration: Hx.Theme.durFast } }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 10
                    Text {
                        Layout.fillWidth: true
                        text: item.modelData
                        color: item.checked ? Hx.Theme.brand : item.index === menu.dangerIndex ? Hx.Theme.destructive : Hx.Theme.foreground
                        font.pixelSize: 13
                    }
                    Text {
                        visible: text !== ""
                        text: menu.hints[item.index] || ""
                        color: Hx.Theme.textFaint
                        font.pixelSize: 11
                    }
                    // 有开关项时勾总占位, 快捷键列对齐
                    Hx.IconButton { visible: item.checked || menu.checks.length > 0; size: 16; iconSize: 16; iconName: "check"; enabled: false; active: true; opacity: item.checked ? 1 : 0 }
                }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        menu.picked(item.index);
                        menu.close();
                    }
                }
            }
        }
    }
}
