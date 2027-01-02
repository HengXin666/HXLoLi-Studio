// 设置页的更新一行: 当前版本与状态, 下载进度, 按状态给出 检查 / 安装 / 重启 按钮
import QtQuick
import QtQuick.Layouts
import HxUi as Hx

ColumnLayout {
    id: root
    Layout.fillWidth: true
    spacing: 8

    readonly property string st: updater.state
    readonly property var action: st === "available" ? { t: "下载并安装", f: () => updater.install() }
        : st === "ready" ? { t: "立即重启", f: () => updater.restart() }
        : st === "error" && updater.latest !== "" ? { t: "重试", f: () => updater.install() }
        : st === "checking" || st === "downloading" || st === "unsupported" ? null
        : { t: "检查更新", f: () => updater.check() }

    RowLayout {
        Layout.fillWidth: true
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text { text: "当前版本 " + app.version; color: Hx.Theme.foreground; font.pixelSize: 13 }
            Text {
                Layout.fillWidth: true
                text: updater.message
                visible: text.length > 0
                wrapMode: Text.Wrap
                color: root.st === "error" ? Hx.Theme.destructive : root.st === "available" || root.st === "ready" ? Hx.Theme.brand : Hx.Theme.textFaint
                font.pixelSize: 11
            }
        }
        Text {
            visible: updater.notesUrl !== "" && (root.st === "available" || root.st === "ready")
            text: "更新说明"
            color: notesArea.containsMouse ? Hx.Theme.brand : Hx.Theme.mutedForeground
            font.pixelSize: 12
            MouseArea { id: notesArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: Qt.openUrlExternally(updater.notesUrl) }
        }
        Hx.Button {
            visible: root.action !== null
            size: "sm"
            kind: "primary"
            text: root.action ? root.action.t : ""
            onClicked: root.action.f()
        }
    }
    Rectangle {
        visible: root.st === "downloading"
        Layout.fillWidth: true
        implicitHeight: 4
        radius: 2
        color: Hx.Theme.pressed
        Rectangle { width: parent.width * updater.progress; height: parent.height; radius: 2; color: Hx.Theme.brand }
    }
}
