// 圆角输入框: 浅底, 聚焦时边框变主色; 可带左侧图标
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import HxUi as Hx

Rectangle {
    id: box
    property alias text: field.text
    property alias placeholder: field.placeholderText
    property alias field: field
    property string icon: ""
    signal accepted()
    signal editingFinished()

    implicitWidth: 220
    implicitHeight: 36
    radius: height / 2
    color: Hx.Theme.hover
    border.color: field.activeFocus ? Hx.Theme.brand : Hx.Theme.border
    Behavior on border.color { ColorAnimation { duration: Hx.Theme.durFast } }

    function focusField() { field.forceActiveFocus(); field.selectAll(); }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: box.icon !== "" ? 10 : 14
        anchors.rightMargin: 12
        Hx.IconButton { visible: box.icon !== ""; size: 20; iconSize: 16; iconName: box.icon; enabled: false; opacity: 0.6 }
        TextField {
            id: field
            Layout.fillWidth: true
            placeholderTextColor: Hx.Theme.textFaint
            color: Hx.Theme.foreground
            selectionColor: Hx.Theme.brandSoft
            selectedTextColor: Hx.Theme.foreground
            font.pixelSize: 13
            background: null
            onAccepted: box.accepted()
            onEditingFinished: box.editingFinished()
        }
    }
}
