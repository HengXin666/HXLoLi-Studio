// 主窗口左侧栏 (HX Sidebar, 玻璃材质): 曲库来源, 分组 (带封面), 本地文件夹; 底部是写作与设置入口.
// 收起与展开由 AppWindow 管 (写作页与专注模式收起)
import QtQuick
import QtQuick.Layouts
import HxUi as Hx

Hx.Sidebar {
    id: pane
    property int page: 0
    signal navigate(int page)
    signal addFolder()

    appIcon: "qrc:/icons/hxloli-studio.png"
    appVersion: "v" + app.version
    headerButtons: false

    Hx.SidebarSection { text: "曲库" }
    Repeater {
        model: [{ t: "全部歌曲", o: 0, i: "library" },
                { t: "博客曲库", o: 1, i: "cloud" },
                { t: "本地音乐", o: 2, i: "folder" }]
        delegate: Hx.SidebarItem {
            required property var modelData
            text: modelData.t
            iconName: modelData.i
            selected: pane.page === 0 && tracks.origin === modelData.o && tracks.group === ""
            onClicked: { pane.navigate(0); tracks.origin = modelData.o; tracks.group = ""; }
        }
    }

    Hx.SidebarSection {
        text: "分组"
        // 本地音乐的分组方式
        Hx.SegmentedControl {
            visible: tracks.origin === 2
            size: "sm"
            model: ["文件夹", "专辑", "歌手"]
            currentIndex: tracks.groupBy
            onActivated: i => tracks.groupBy = i
        }
    }
    Repeater {
        model: tracks.groups
        delegate: Hx.SidebarItem {
            required property var modelData
            text: modelData.name
            image: modelData.cover
            iconName: "music"
            count: modelData.count
            selected: pane.page === 0 && tracks.group === modelData.name
            onClicked: { pane.navigate(0); tracks.group = (tracks.group === modelData.name ? "" : modelData.name); }
        }
    }

    Hx.SidebarSection {
        text: "本地文件夹"
        Hx.IconButton { size: 22; iconSize: 14; iconName: "refresh-cw"; tip: "重新扫描曲库"; onClicked: app.refreshLibrary() }
        Hx.IconButton { size: 22; iconSize: 14; iconName: "folder-plus"; tip: "添加文件夹"; onClicked: pane.addFolder() }
    }
    Repeater {
        model: app.musicDirs
        delegate: Hx.SidebarItem {
            id: dirRow
            required property string modelData
            required property int index
            text: modelData.replace(/^\/home\/[^/]+/, "~")
            iconName: "folder"
            muted: true
            Hx.IconButton {
                anchors.right: parent.right
                anchors.rightMargin: Hx.Theme.space1
                anchors.verticalCenter: parent.verticalCenter
                visible: dirRow.hovered || activeFocus
                size: 22
                iconSize: 12
                iconName: "x"
                tip: "移除这个文件夹"
                onClicked: app.removeMusicDir(dirRow.index)
            }
        }
    }

    footer: [
        Hx.SidebarItem { text: "写作"; iconName: "square-pen"; selected: pane.page === 2; onClicked: pane.navigate(2) },
        Hx.SidebarItem { text: "设置与性能"; iconName: "settings"; selected: pane.page === 1; onClicked: pane.navigate(1) }
    ]
}
