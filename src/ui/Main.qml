// 主窗口: 无边圆角窗口, 自绘标题栏; 左侧曲库与分组 (带封面), 中间曲目列表, 写作页或设置与性能页, 底部播放条.
// 关窗只是隐藏, 托盘里还在; 进写作页时侧栏带动画收起, 标题栏换成返回音乐与写作的按钮, 播放条按写作页的选择
// 留着, 收成文件树下的迷你播放器或隐藏 (离开写作页恢复); 专注模式再收起标题栏与播放条并全屏
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1160
    height: 740
    minimumWidth: 900
    minimumHeight: 560
    visible: false
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"
    title: player.current >= 0 ? player.title + " · " + Qt.application.displayName : Qt.application.displayName
    font.family: Theme.fontFamily
    // Basic 风格的菜单与滚动条按调色板着色, 统一成暗色
    palette.window: Theme.surface0
    palette.windowText: Theme.text
    palette.base: Theme.surface0
    palette.text: Theme.text
    palette.button: Theme.surface0
    palette.buttonText: Theme.text
    palette.light: "#26222b"
    palette.midlight: "#2c2732"
    palette.mid: "#4a4452"
    palette.dark: "#5a5363"
    palette.highlight: Theme.accent
    palette.highlightedText: "#17151a"

    property int page: 0 // 0 曲库, 1 设置与性能, 2 写作
    property bool focusMode: false
    property int visibilityBeforeFocus: Window.Windowed
    // 写作页与专注模式只留文件树一条侧栏
    readonly property bool navCollapsed: page === 2 || focusMode
    readonly property bool maximized: visibility === Window.Maximized || visibility === Window.FullScreen
    readonly property int r: maximized ? 0 : Theme.radiusLg

    function toggleMaximized() { if (maximized) showNormal(); else showMaximized(); }
    function openAbout() { about.open(); }
    function pickRepo() { repoPicker.open(writer.repo); }
    function toggleFocus() {
        if (!focusMode) {
            visibilityBeforeFocus = visibility;
            focusMode = true;
            showFullScreen();
        } else {
            focusMode = false;
            if (visibilityBeforeFocus === Window.Maximized) showMaximized(); else showNormal();
        }
    }
    onPageChanged: if (page !== 2 && focusMode) toggleFocus()

    // 写作页里空格, Ctrl+方向键归编辑器
    Shortcut { enabled: win.page !== 2; sequence: "Space"; onActivated: player.toggle() }
    Shortcut { enabled: win.page !== 2; sequence: "Ctrl+F"; onActivated: { win.page = 0; search.focusField(); } }
    Shortcut { enabled: win.page !== 2; sequence: "Ctrl+Right"; onActivated: player.next() }
    Shortcut { enabled: win.page !== 2; sequence: "Ctrl+Left"; onActivated: player.prev() }

    // 回到窗口: write.json, VSCode 设置与打开的文件可能在外部改过
    onActiveChanged: if (active && page === 2 && writePage.started) { writer.reload(); writer.command({ type: "refresh" }); }
    Connections {
        target: app
        function onWriterRequested() { win.page = 2; }
    }
    Connections {
        target: writer
        function onToast(text, error) { toast.show(text, error); }
    }

    // 性能页只在看得见时采样
    Binding { target: perf; property: "active"; value: win.visible && win.page === 1 && win.visibility !== Window.Minimized }
    // 列表的正在播放标记只在看得见时算电平
    Binding { target: player.meter; property: "enabled"; value: win.visible && win.page === 0 && win.visibility !== Window.Minimized }

    AboutDialog { id: about }
    FolderPicker { id: folderPicker; onPicked: folder => app.addMusicDir(folder) }
    FolderPicker {
        id: repoPicker
        title: "选择博客仓库"
        places: (writer.repo, writer.places())
        markIcon: Theme.icon.edit
        describe: path => writer.describeRepo(path)
        onPicked: folder => writer.setRepo(folder)
    }

    Rectangle {
        id: frame
        anchors.fill: parent
        radius: win.r
        color: Theme.bg
        border.color: Theme.borderStrong
        border.width: win.maximized ? 0 : 1

        RowLayout {
            anchors.fill: parent
            anchors.margins: frame.border.width
            spacing: 0

            // ---- 侧栏 ----
            Rectangle {
                id: nav
                Layout.preferredWidth: win.navCollapsed ? 0 : 236
                Behavior on Layout.preferredWidth { NumberAnimation { duration: Theme.durMed; easing.type: Easing.OutCubic } }
                visible: Layout.preferredWidth > 0
                opacity: win.navCollapsed ? 0 : 1
                Behavior on opacity { NumberAnimation { duration: Theme.durMed } }
                clip: true
                Layout.fillHeight: true
                color: Theme.surface0
                radius: win.r
                // 右侧两个角不要圆角
                Rectangle { anchors.right: parent.right; width: parent.radius; height: parent.height; color: parent.color }
                Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.border }

                // 定宽贴右边: 收起时内容整体向左滑出, 不被挤压
                ColumnLayout {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.margins: 14
                    anchors.topMargin: 16
                    width: 236 - 28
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
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: about.open() }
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
                            selected: win.page === 0 && tracks.origin === modelData.o && tracks.group === ""
                            onClicked: { win.page = 0; tracks.origin = modelData.o; tracks.group = ""; }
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
                            selected: win.page === 0 && tracks.group === modelData.name
                            onClicked: { win.page = 0; tracks.group = (tracks.group === modelData.name ? "" : modelData.name); }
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
                        NavItem { text: "添加文件夹"; icon: Theme.icon.folderAdd; onClicked: folderPicker.open() }
                        IconButton { path: Theme.icon.refresh; tip: "重新扫描曲库"; onClicked: app.refreshLibrary() }
                    }
                    NavItem { text: "写作"; icon: Theme.icon.edit; selected: win.page === 2; onClicked: win.page = 2 }
                    NavItem {
                        text: "设置与性能"
                        icon: Theme.icon.speed
                        selected: win.page === 1
                        onClicked: win.page = 1
                    }
                }
            }

            // ---- 右侧 ----
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                TitleBar {
                    visible: !win.focusMode
                    window: win
                    writing: win.page === 2
                    tools: Component { WriteTools { page: writePage } }
                    Layout.fillWidth: true
                    onBack: win.page = 0
                }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: win.page

                    // 曲库页
                    ColumnLayout {
                        spacing: 0
                        opacity: win.page === 0 ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: Theme.durMed } }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 20
                            Layout.rightMargin: 20
                            Layout.bottomMargin: 10
                            spacing: 14
                            ColumnLayout {
                                spacing: 2
                                Text {
                                    text: tracks.group !== "" ? tracks.group : ["全部歌曲", "博客曲库", "本地音乐"][tracks.origin]
                                    color: Theme.text
                                    font.pixelSize: 22
                                    font.bold: true
                                }
                                Text {
                                    text: tracks.count + " 首" + (app.libraryStatus !== "" ? "  ·  " + app.libraryStatus : "")
                                    color: app.libraryStatus !== "" ? Theme.gold : Theme.textFaint
                                    font.pixelSize: 12
                                }
                            }
                            Item { Layout.fillWidth: true }
                            FieldBox {
                                id: search
                                Layout.preferredWidth: search.field.activeFocus || search.text.length ? 300 : 220
                                Behavior on Layout.preferredWidth { NumberAnimation { duration: Theme.durMed; easing.type: Easing.OutCubic } }
                                icon: Theme.icon.search
                                placeholder: "搜索歌名, 歌手, 专辑"
                                onTextChanged: tracks.query = text
                            }
                            // 排序
                            PillButton {
                                icon: Theme.icon.sort
                                text: ["默认顺序", "歌名", "歌手", "最近添加", "时长"][tracks.sortBy]
                                onClicked: sortMenu.opened ? sortMenu.close() : sortMenu.open()
                                OptionMenu {
                                    id: sortMenu
                                    y: parent.height + 6
                                    x: parent.width - width
                                    options: ["默认顺序", "歌名", "歌手", "最近添加", "时长"]
                                    current: tracks.sortBy
                                    onPicked: i => tracks.sortBy = i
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
                        Rectangle { Layout.fillWidth: true; Layout.leftMargin: 20; Layout.rightMargin: 20; height: 1; color: Theme.border }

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
                            spacing: 2
                            boundsBehavior: Flickable.StopAtBounds
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                            displaced: Transition { NumberAnimation { properties: "y"; duration: Theme.dur; easing.type: Easing.OutCubic } }
                            // 全部歌曲滚到底 (或一屏放得下) 才扫本地歌, 首屏只有博客曲库
                            readonly property bool wantsLocal: atYEnd && count > 0 && contentHeight > 0 && tracks.origin === 0 && tracks.group === ""
                            onWantsLocalChanged: if (wantsLocal) tracks.loadLocal()
                            delegate: TrackRow {
                                width: list.width - 12
                                onActivated: tracks.play(index)
                            }
                            Column {
                                anchors.centerIn: parent
                                visible: list.count === 0
                                spacing: 12
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: tracks.scanning && tracks.origin !== 1 ? "正在扫描本地歌曲…" : tracks.origin === 2 ? "这里还没有本地歌曲" : (tracks.query !== "" ? "没有匹配的歌" : "曲库加载中…")
                                    color: Theme.textFaint
                                    font.pixelSize: 14
                                }
                                PillButton {
                                    visible: tracks.origin === 2 && !tracks.scanning
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    kind: "accent"
                                    icon: Theme.icon.folderAdd
                                    text: "添加音乐文件夹"
                                    onClicked: folderPicker.open()
                                }
                            }
                        }
                    }

                    PerfPage {
                        id: perfPage
                        opacity: win.page === 1 ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: Theme.durMed } }
                    }

                    WritePage {
                        id: writePage
                        shown: win.page === 2 && win.visible
                        focusMode: win.focusMode
                        bottomRadius: playerFrame.shown ? 0 : Math.max(0, win.r - 1)
                        opacity: win.page === 2 ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: Theme.durMed } }
                        onToggleFocus: win.toggleFocus()
                        onOpenSettings: { win.page = 1; perfPage.showWriter(); }
                        onPickRepo: win.pickRepo()
                    }
                }

                // ---- 播放条 ----
                // 高度动画收起, 内容定高贴顶, 不被挤压
                Rectangle {
                    id: playerFrame
                    readonly property bool shown: !win.focusMode && (win.page !== 2 || writePage.playerMode === "full")
                    Layout.fillWidth: true
                    Layout.preferredHeight: shown ? 92 : 0
                    Behavior on Layout.preferredHeight { NumberAnimation { duration: Theme.durMed; easing.type: Easing.OutCubic } }
                    visible: Layout.preferredHeight > 0
                    // 进度条压在顶边外 9px, 只在收起的动画里裁掉
                    clip: Layout.preferredHeight < 92
                    color: Theme.surface0
                    radius: win.r
                    // 只留右下角圆角; 侧栏收起时左下角也圆
                    Rectangle { width: parent.width; height: parent.radius; color: parent.color }
                    Rectangle { width: parent.radius; height: nav.visible ? parent.height : parent.radius; color: parent.color }
                    Rectangle { width: parent.width; height: 1; color: Theme.border }
                    PlayerBar {
                        width: parent.width
                        height: 92
                        collapsible: win.page === 2
                        onCollapse: writer.setLayout("player", "mini")
                    }
                }
            }
        }
    }

    // 性能脚本, 只在 HXDL_PERF_SCRIPT=1 时建
    Loader { active: perfTrace.scripted; source: "PerfScript.qml"; onLoaded: { item.win = win; item.list = list; } }

    Toast { id: toast; y: parent.height - height - (playerFrame.shown ? 116 : 48) }

    // 无边窗口的边缘缩放 (KWin 支持 startSystemResize)
    component Edge: MouseArea {
        property int edges
        hoverEnabled: true
        enabled: !win.maximized
        onPressed: win.startSystemResize(edges)
    }
    Edge { edges: Qt.LeftEdge; x: 0; y: 8; width: 5; height: parent.height - 16; cursorShape: Qt.SizeHorCursor }
    Edge { edges: Qt.RightEdge; x: parent.width - 5; y: 8; width: 5; height: parent.height - 16; cursorShape: Qt.SizeHorCursor }
    Edge { edges: Qt.TopEdge; x: 8; y: 0; width: parent.width - 16; height: 5; cursorShape: Qt.SizeVerCursor }
    Edge { edges: Qt.BottomEdge; x: 8; y: parent.height - 5; width: parent.width - 16; height: 5; cursorShape: Qt.SizeVerCursor }
    Edge { edges: Qt.LeftEdge | Qt.TopEdge; width: 10; height: 10; cursorShape: Qt.SizeFDiagCursor }
    Edge { edges: Qt.RightEdge | Qt.BottomEdge; x: parent.width - 10; y: parent.height - 10; width: 10; height: 10; cursorShape: Qt.SizeFDiagCursor }
    Edge { edges: Qt.RightEdge | Qt.TopEdge; x: parent.width - 10; width: 10; height: 10; cursorShape: Qt.SizeBDiagCursor }
    Edge { edges: Qt.LeftEdge | Qt.BottomEdge; y: parent.height - 10; width: 10; height: 10; cursorShape: Qt.SizeBDiagCursor }

    component SectionLabel: Text {
        color: Theme.textFaint
        font.pixelSize: 11
        font.letterSpacing: 1
        Layout.leftMargin: 8
    }
    component HeaderText: Text {
        color: Theme.textFaint
        font.pixelSize: 11
        elide: Text.ElideRight
    }
}
