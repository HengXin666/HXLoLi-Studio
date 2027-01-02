// 曲库页: 标题与曲目数, 搜索 (Ctrl+F), 排序菜单, 表头与曲目列表; 全部歌曲滚到底才扫本地歌
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import HxUi as Hx

ColumnLayout {
    id: lib
    property bool shown: false
    property alias list: list
    signal addFolder()
    function focusSearch() { search.focusField(); }
    readonly property var sortNames: ["默认顺序", "歌名", "歌手", "最近添加", "时长"]
    spacing: 0

    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: Hx.Theme.space5
        Layout.rightMargin: Hx.Theme.space5
        Layout.topMargin: Hx.Theme.space2
        Layout.bottomMargin: Hx.Theme.space3
        spacing: Hx.Theme.space3
        ColumnLayout {
            spacing: 2
            Text {
                text: tracks.group !== "" ? tracks.group : ["全部歌曲", "博客曲库", "本地音乐"][tracks.origin]
                color: Hx.Theme.foreground
                font.pixelSize: Hx.Theme.fontTitle
                font.weight: Font.DemiBold
            }
            Text {
                text: tracks.count + " 首" + (app.libraryStatus !== "" ? "  ·  " + app.libraryStatus : "")
                color: app.libraryStatus !== "" ? Hx.Theme.warning : Hx.Theme.textFaint
                font.pixelSize: Hx.Theme.fontCaption
            }
        }
        Item { Layout.fillWidth: true }
        Hx.SearchField {
            id: search
            Layout.preferredWidth: 220
            expandedWidth: 300
            placeholderText: "搜索歌名, 歌手, 专辑"
            onTextChanged: tracks.query = text
        }
        Hx.Button {
            id: sortButton
            iconName: "arrow-down-wide-narrow"
            text: lib.sortNames[tracks.sortBy]
            tip: "排序"
            onClicked: sortMenu.popup(sortButton, sortButton.width - sortMenu.width, sortButton.height + 4)
            Hx.Menu {
                id: sortMenu
                origin: Popup.TopRight
                model: lib.sortNames.map((t, i) => ({ id: i, text: t, checkable: true, checked: tracks.sortBy === i }))
                onTriggered: id => tracks.sortBy = id
            }
        }
    }

    // 表头
    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 18
        Layout.rightMargin: 32
        Layout.preferredHeight: 26
        spacing: 12
        HeaderText { text: "#"; Layout.preferredWidth: 36; horizontalAlignment: Text.AlignHCenter }
        HeaderText { text: "歌曲"; Layout.fillWidth: true; Layout.leftMargin: 52 }
        HeaderText { text: tracks.origin === 2 ? "专辑" : "专辑 / 番剧"; Layout.preferredWidth: Math.max(90, (list.width - 20) * 0.24) }
        HeaderText { text: "时长"; Layout.preferredWidth: 56; horizontalAlignment: Text.AlignRight }
        HeaderText { text: "歌词"; Layout.preferredWidth: 76; horizontalAlignment: Text.AlignHCenter }
        HeaderText { text: "来源"; Layout.preferredWidth: 48; horizontalAlignment: Text.AlignHCenter }
    }
    Hx.Divider { Layout.fillWidth: true; Layout.leftMargin: 20; Layout.rightMargin: 20 }

    ListView {
        id: list
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.leftMargin: 10
        Layout.rightMargin: 10
        Layout.topMargin: 4
        clip: true
        model: tracks
        // 滚出去的行放回池里给新出现的行用, 不再每行重建
        reuseItems: true
        // 上下各预建两屏的行: 新行与它的封面在滚进视口前就建好; 缓冲区里的行由 ListView 异步孵化, 不卡当前帧
        cacheBuffer: Math.max(0, height * 2)
        spacing: 2
        boundsBehavior: Flickable.StopAtBounds
        // 滚轮走 HX 的平滑滚动 (临界阻尼弹簧, 不回弹)
        Hx.HxSmoothScroll.duration: Hx.Theme.durBase
        ScrollBar.vertical: Hx.ScrollBar {}
        displaced: Transition { NumberAnimation { properties: "y"; duration: Hx.Theme.durFast; easing.type: Easing.OutCubic } }
        // 全部歌曲滚到底 (或一屏放得下) 才扫本地歌, 首屏只有博客曲库; 换页时列表看不见, 那时的 atYEnd 不算
        readonly property bool wantsLocal: lib.shown && visible && height > 0 && atYEnd && count > 0 && contentHeight > 0 && tracks.origin === 0 && tracks.group === ""
        onWantsLocalChanged: if (wantsLocal) tracks.loadLocal()
        delegate: TrackRow {
            width: list.width - 12
            onActivated: tracks.play(index)
        }
        Hx.EmptyState {
            anchors.centerIn: parent
            visible: list.count === 0
            iconName: tracks.origin === 2 ? "folder" : "music"
            title: tracks.scanning && tracks.origin !== 1 ? "正在扫描本地歌曲…" : tracks.origin === 2 ? "这里还没有本地歌曲" : (tracks.query !== "" ? "没有匹配的歌" : "曲库加载中…")
            actionText: tracks.origin === 2 && !tracks.scanning ? "添加音乐文件夹" : ""
            actionIcon: "folder-plus"
            onAction: lib.addFolder()
        }
    }

    component HeaderText: Text {
        color: Hx.Theme.textFaint
        font.pixelSize: Hx.Theme.fontCaption
        elide: Text.ElideRight
    }
}
