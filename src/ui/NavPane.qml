// 主窗口左侧栏: 程序名, 曲库来源, 分组 (带封面), 本地文件夹, 写作与设置入口; 定宽, 收起由主窗口平移
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: pane
    property int page: 0
    signal navigate(int page)
    signal openAbout()
    signal addFolder()

    width: 236
    color: Theme.surface0
    // 右侧两个角不要圆角
    Rectangle { anchors.right: parent.right; width: parent.radius; height: parent.height; color: parent.color }
    Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.border }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        anchors.topMargin: 16
        spacing: 4

        RowLayout {
            spacing: 10
            Layout.bottomMargin: 14
            Layout.leftMargin: 4
            Image {
                source: "qrc:/icons/hxloli-studio.png"
                sourceSize: Qt.size(76, 76)
                Layout.preferredWidth: 38
                Layout.preferredHeight: 38
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: pane.openAbout() }
            }
            ColumnLayout {
                spacing: 0
                Text { text: Qt.application.displayName; color: Theme.text; font.pixelSize: 16; font.bold: true }
                Text { text: "v" + app.version; color: Theme.textFaint; font.pixelSize: 11 }
            }
        }

        SectionLabel { text: "曲库" }
        Repeater {
            model: [{ t: "全部歌曲", o: 0, i: Theme.icon.library },
                    { t: "博客曲库", o: 1, i: Theme.icon.cloud },
                    { t: "本地音乐", o: 2, i: Theme.icon.folder }]
            delegate: NavItem {
                required property var modelData
                text: modelData.t
                icon: modelData.i
                selected: pane.page === 0 && tracks.origin === modelData.o && tracks.group === ""
                onClicked: { pane.navigate(0); tracks.origin = modelData.o; tracks.group = ""; }
            }
        }

        RowLayout {
            Layout.topMargin: 12
            SectionLabel { text: "分组"; Layout.fillWidth: true }
            // 本地音乐的分组方式
            Repeater {
                model: tracks.origin === 2 ? ["文件夹", "专辑", "歌手"] : []
                delegate: Text {
                    required property string modelData
                    required property int index
                    text: modelData
                    color: tracks.groupBy === index ? Theme.accent : Theme.textFaint
                    font.pixelSize: 11
                    MouseArea { anchors.fill: parent; anchors.margins: -4; cursorShape: Qt.PointingHandCursor; onClicked: tracks.groupBy = index }
                }
            }
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            model: tracks.groups
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            add: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.durMed } }
            delegate: NavItem {
                required property var modelData
                width: ListView.view.width
                text: modelData.name
                cover: modelData.cover
                showCover: true
                count: modelData.count
                selected: pane.page === 0 && tracks.group === modelData.name
                onClicked: { pane.navigate(0); tracks.group = (tracks.group === modelData.name ? "" : modelData.name); }
            }
        }

        SectionLabel { text: "本地文件夹"; Layout.topMargin: 6 }
        Repeater {
            model: app.musicDirs
            delegate: RowLayout {
                id: dirRow
                required property string modelData
                required property int index
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Text {
                    Layout.fillWidth: true
                    text: dirRow.modelData.replace(/^\/home\/[^/]+/, "~")
                    color: Theme.textDim
                    font.pixelSize: 12
                    elide: Text.ElideMiddle
                }
                IconButton { size: 24; iconSize: 12; path: Theme.icon.close; tip: "移除这个文件夹"; onClicked: app.removeMusicDir(dirRow.index) }
            }
        }
        RowLayout {
            spacing: 2
            NavItem { text: "添加文件夹"; icon: Theme.icon.folderAdd; onClicked: pane.addFolder() }
            IconButton { path: Theme.icon.refresh; tip: "重新扫描曲库"; onClicked: app.refreshLibrary() }
        }
        NavItem { text: "写作"; icon: Theme.icon.edit; selected: pane.page === 2; onClicked: pane.navigate(2) }
        NavItem {
            text: "设置与性能"
            icon: Theme.icon.speed
            selected: pane.page === 1
            onClicked: pane.navigate(1)
        }
    }

    component SectionLabel: Text {
        color: Theme.textFaint
        font.pixelSize: 11
        font.letterSpacing: 1
        Layout.leftMargin: 8
    }
}
