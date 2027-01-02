// 侧栏项, 也是写作页文件树的行: 可带封面, 矢量图标或图片图标, 右侧数量或 Git 徽标; 悬停与选中带过渡; 文件树里可原地改名
import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import HxUi as Hx

Rectangle {
    id: nav
    property string text
    property string icon: ""       // Theme.icon 里的路径
    property url cover: ""         // 有封面时画封面
    property bool showCover: false
    property int count: -1
    property bool selected: false
    property int indent: 0         // 文件树的层级缩进
    property bool dense: false     // 文件树用的矮行
    property url iconSource: ""    // 图片图标 (文件树的 VSCode 图标), 有时代替 icon
    property bool editing: false   // 原地改名: 文字换成输入框
    property string editText: ""
    property string badge: ""     // 文件树的 Git 状态字母, 文件夹是圆点
    property color badgeColor: ink
    // 文件树按 VSCode 主题换色, 侧栏用默认的主窗口配色
    property color fillSelected: Hx.Theme.brandSoft
    property color fillHover: Hx.Theme.hover
    property color ink: Hx.Theme.mutedForeground
    property color inkHover: Hx.Theme.foreground
    property color inkSelected: Hx.Theme.brand
    property color bar: Hx.Theme.brand
    readonly property bool hovered: area.containsMouse
    signal clicked()
    signal menuRequested(real x, real y)
    signal edited(string text)
    signal editCanceled()

    Layout.fillWidth: true
    implicitHeight: showCover ? 44 : dense ? 30 : 36
    radius: Hx.Theme.radiusSm
    color: selected ? fillSelected : (area.containsMouse || editing ? fillHover : "transparent")
    Behavior on color { ColorAnimation { duration: Hx.Theme.durFast } }

    // 选中时左侧的主色竖条
    Rectangle {
        width: 3
        height: nav.selected ? parent.height * 0.5 : 0
        radius: 2
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        color: nav.bar
        Behavior on height { NumberAnimation { duration: Hx.Theme.durFast; easing.type: Easing.OutCubic } }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10 + nav.indent
        anchors.rightMargin: 10
        spacing: nav.dense ? 8 : 10
        Cover {
            visible: nav.showCover
            source: nav.cover
            size: 30
        }
        Shape {
            id: navIcon
            visible: !nav.showCover && nav.icon !== "" && nav.iconSource.toString() === ""
            readonly property int px: nav.dense ? 16 : 18
            Layout.preferredWidth: px
            Layout.preferredHeight: px
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: -1
                fillColor: nav.selected ? nav.inkSelected : nav.ink
                scale: Qt.size(navIcon.px / 24, navIcon.px / 24)
                PathSvg { path: nav.icon }
            }
        }
        Image {
            visible: !nav.showCover && nav.iconSource.toString() !== ""
            source: nav.iconSource
            readonly property int px: nav.dense ? 16 : 18
            sourceSize: Qt.size(px * 2, px * 2)
            Layout.preferredWidth: px
            Layout.preferredHeight: px
            asynchronous: true
        }
        Text {
            id: label
            visible: !nav.editing
            Layout.fillWidth: true
            text: nav.text
            color: nav.selected ? nav.inkSelected : (area.containsMouse ? nav.inkHover : nav.ink)
            font.pixelSize: 13
            elide: Text.ElideRight
            Behavior on color { ColorAnimation { duration: Hx.Theme.durFast } }
        }
        FieldBox {
            id: editor
            visible: nav.editing
            Layout.fillWidth: true
            implicitHeight: nav.implicitHeight - 6
            // 回车或失焦提交, 同 VSCode; Esc 放弃
            property bool done: false
            onAccepted: { done = true; nav.edited(text); }
            onEditingFinished: if (!done && nav.editing) { done = true; nav.edited(text); }
            Keys.onEscapePressed: { done = true; nav.editCanceled(); }
        }
        Text {
            visible: nav.badge !== "" && !nav.editing
            text: nav.badge
            color: nav.badgeColor
            font.pixelSize: 11
        }
        Text {
            visible: nav.count >= 0
            text: nav.count
            color: Hx.Theme.textFaint
            font.pixelSize: 11
        }
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        enabled: !nav.editing
        cursorShape: Qt.PointingHandCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: e => e.button === Qt.RightButton ? nav.menuRequested(e.x, e.y) : nav.clicked()
    }
    onEditingChanged: if (editing) {
        editor.done = false;
        editor.text = editText;
        editor.field.forceActiveFocus();
        // 文件名先选中扩展名之前的部分, 同 VSCode
        const dot = editText.lastIndexOf(".");
        editor.field.select(0, dot > 0 ? dot : editText.length);
    }
    ToolTipLite { text: nav.text; shown: area.containsMouse && label.truncated }
}
