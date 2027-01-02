// 自绘的文件夹选择器: 常用位置, 路径面包屑, 子文件夹列表 (单击进入), 当前文件夹的说明, "选这个文件夹";
// 默认用来加音乐文件夹 (数这一层有几首歌), 选博客仓库时由 describe 给出说明
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Qt.labs.folderlistmodel
import HxUi as Hx

Hx.Dialog {
    id: picker
    signal picked(url folder)

    property string heading: "添加音乐文件夹"
    property var places: app.musicPlaces()
    property string markIcon: "list-music"   // 常用位置里 mark 为真的项用这个 Lucide 图标
    // path => {text, good}; 不给时数这一层的歌
    property var describe: null

    dialogWidth: 720
    height: Math.min(520, Overlay.overlay ? Overlay.overlay.height - 80 : 520)
    padding: 0

    property url folder: "file://" + app.homeDir()
    readonly property string path: decodeURIComponent(folder.toString().replace(/^file:\/\//, ""))

    function go(p) { folder = "file://" + p; }
    function up() { const p = path.replace(/\/[^/]+\/?$/, ""); go(p === "" ? "/" : p); }
    function open(start) {
        if (start) go(start);
        visible = true;
    }

    readonly property var note: describe ? describe(path)
        : songs.count > 0 ? { text: "这个文件夹里有 " + songs.count + " 首歌 (子文件夹也会一起扫描)", good: true }
        : { text: "这一层没有歌, 子文件夹里的也会扫描", good: false }

    // 打开时才列目录
    FolderListModel {
        id: dirs
        folder: picker.visible ? picker.folder : ""
        showFiles: false
        showDotAndDotDot: false
        showHidden: false
        sortCaseSensitive: false
    }
    FolderListModel {
        id: songs
        folder: picker.visible && !picker.describe ? picker.folder : ""
        showDirs: false
        nameFilters: ["*.mp3", "*.flac", "*.m4a", "*.ogg", "*.opus", "*.wav", "*.aac", "*.ape",
                      "*.MP3", "*.FLAC", "*.M4A"]
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.preferredHeight: picker.height
        spacing: 0
        // 常用位置
        Rectangle {
            Layout.preferredWidth: 190
            Layout.fillHeight: true
            color: Hx.Theme.hover
            radius: Hx.Theme.radiusXl
            Rectangle { anchors.right: parent.right; width: parent.radius; height: parent.height; color: parent.color }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                anchors.topMargin: 18
                spacing: 2
                Text { text: "常用位置"; color: Hx.Theme.textFaint; font.pixelSize: 11; Layout.leftMargin: 8; Layout.bottomMargin: 6 }
                Repeater {
                    model: picker.visible ? picker.places : []
                    delegate: NavItem {
                        required property var modelData
                        text: modelData.name
                        icon: modelData.mark ? picker.markIcon : "folder"
                        selected: picker.path === modelData.path
                        onClicked: picker.go(modelData.path)
                    }
                }
                Item { Layout.fillHeight: true }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 18
            spacing: 10

            Text { text: picker.heading; color: Hx.Theme.foreground; font.pixelSize: 17; font.bold: true }

            // 面包屑
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                Hx.IconButton { size: 28; iconSize: 16; iconName: "skip-back"; tip: "上一级"; enabled: picker.path !== "/"; onClicked: picker.up() }
                Flickable {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 28
                    contentWidth: crumbs.implicitWidth
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    onContentWidthChanged: contentX = Math.max(0, contentWidth - width)
                    Row {
                        id: crumbs
                        height: parent.height
                        spacing: 2
                        Repeater {
                            model: picker.path === "/" ? [""] : picker.path.split("/")
                            delegate: Row {
                                required property string modelData
                                required property int index
                                height: 28
                                Hx.IconButton { visible: index > 0; size: 14; iconSize: 14; iconName: "chevron-right"; enabled: false; opacity: 0.5; anchors.verticalCenter: parent.verticalCenter }
                                Rectangle {
                                    height: 24
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: crumb.implicitWidth + 12
                                    radius: 6
                                    color: crumbArea.containsMouse ? Hx.Theme.pressed : "transparent"
                                    Behavior on color { ColorAnimation { duration: Hx.Theme.durFast } }
                                    Text { id: crumb; anchors.centerIn: parent; text: index === 0 ? "/" : modelData; color: Hx.Theme.mutedForeground; font.pixelSize: 12 }
                                    MouseArea {
                                        id: crumbArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: picker.go(index === 0 ? "/" : picker.path.split("/").slice(0, index + 1).join("/"))
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Hx.Theme.radiusLg
                color: Hx.Theme.background
                border.color: Hx.Theme.border
                ListView {
                    id: list
                    anchors.fill: parent
                    anchors.margins: 6
                    clip: true
                    model: dirs
                    spacing: 1
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Rectangle {
                        id: d
                        required property string fileName
                        required property string filePath
                        width: list.width - 8
                        height: 36
                        radius: 8
                        color: dArea.containsMouse ? Hx.Theme.hover : "transparent"
                        Behavior on color { ColorAnimation { duration: Hx.Theme.durFast } }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 10
                            Hx.IconButton { size: 20; iconSize: 18; iconName: "folder"; enabled: false; active: dArea.containsMouse; opacity: 1 }
                            Text { Layout.fillWidth: true; text: d.fileName; color: Hx.Theme.foreground; font.pixelSize: 13; elide: Text.ElideRight }
                            Hx.IconButton { size: 16; iconSize: 16; iconName: "chevron-right"; enabled: false; opacity: 0.6; visible: dArea.containsMouse }
                        }
                        MouseArea {
                            id: dArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: picker.go(d.filePath) // 单击就进入, 选当前文件夹用下面的按钮
                        }
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: list.count === 0
                        text: "没有子文件夹"
                        color: Hx.Theme.textFaint
                        font.pixelSize: 13
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Text {
                    Layout.fillWidth: true
                    text: picker.note.text
                    color: picker.note.good ? Hx.Theme.brand : Hx.Theme.textFaint
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
                Hx.Button { text: "取消"; onClicked: picker.close() }
                Hx.Button {
                    text: "选择这个文件夹"
                    kind: "primary"
                    onClicked: { picker.picked(picker.folder); picker.close(); }
                }
            }
        }
    }
}
