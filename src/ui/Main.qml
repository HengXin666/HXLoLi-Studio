// 主窗口: 无边圆角窗口, 自绘标题栏; 左侧曲库与分组 (带封面), 中间曲目列表, 写作页或设置与性能页, 底部播放条.
// 关窗只是隐藏, 托盘里还在; 进写作页时侧栏滑出收起, 标题栏换成返回音乐与写作的按钮, 播放条按写作页的选择
// 留着, 收成文件树下的迷你播放器或隐藏 (离开写作页恢复); 专注模式再收起标题栏与播放条并全屏
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import HxUi as Hx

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
    // Hx.Theme.accent 是中性灰 (不是品牌粉), 这里当中间层次的底色
    palette.light: Hx.Theme.secondary
    palette.midlight: Hx.Theme.accent
    palette.mid: Hx.Theme.textFaint
    palette.dark: Hx.Theme.mutedForeground
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.inkOnAccent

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

        // 内容区换页时一次定好位置与大小; 侧栏与播放条只平移与淡入淡出 (SlideToggle), 动画的每一帧
        // 都不重新布局曲目列表或写作页的网页
        Item {
            id: body
            anchors.fill: parent
            anchors.margins: frame.border.width
            clip: true

            Item {
                id: right
                anchors.fill: parent
                anchors.leftMargin: win.navCollapsed ? 0 : nav.width

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    TitleBar {
                        visible: !win.focusMode
                        window: win
                        writing: win.page === 2
                        tools: Component { WriteTools { page: writePage } }
                        Layout.fillWidth: true
                        onBack: win.page = 0
                    }

                    Item {
                        id: pages
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        // StackLayout 立刻藏起旧页; 新页在渲染线程上淡入并上移一点
                        StackLayout {
                            id: stack
                            width: pages.width
                            height: pages.height
                            currentIndex: win.page
                            onCurrentIndexChanged: { pageFade.restart(); pageRise.restart(); }

                            // 曲库页
                            ColumnLayout {
                                spacing: 0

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
                                    // 上下各预建两屏的行: 新行与它的封面在滚进视口前就建好, 解码完, 往下滚时不再一行行冒出来;
                                    // 缓冲区里的行由 ListView 异步孵化, 不卡当前帧
                                    cacheBuffer: Math.max(0, height * 2)
                                    spacing: 2
                                    boundsBehavior: Flickable.StopAtBounds
                                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                                    displaced: Transition { NumberAnimation { properties: "y"; duration: Theme.dur; easing.type: Easing.OutCubic } }
                                    // 全部歌曲滚到底 (或一屏放得下) 才扫本地歌, 首屏只有博客曲库; 换页时列表看不见, 那时的 atYEnd 不算
                                    readonly property bool wantsLocal: win.page === 0 && visible && height > 0 && atYEnd && count > 0 && contentHeight > 0 && tracks.origin === 0 && tracks.group === ""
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

                            PerfPage { id: perfPage }

                            WritePage {
                                id: writePage
                                shown: win.page === 2 && win.visible
                                focusMode: win.focusMode
                                bottomRadius: playerFrame.shown ? 0 : Math.max(0, win.r - 1)
                                onToggleFocus: win.toggleFocus()
                                onOpenSettings: { win.page = 1; perfPage.showWriter(); }
                                onPickRepo: win.pickRepo()
                            }
                        }
                        OpacityAnimator { id: pageFade; target: stack; from: 0; to: 1; duration: Theme.durMed; easing.type: Easing.OutCubic }
                        YAnimator { id: pageRise; target: stack; from: 12; to: 0; duration: Theme.durMed; easing.type: Easing.OutCubic }
                    }

                    // 播放条占的位置, 换页时一次到位; 条本身叠在下面滑动
                    Item { Layout.fillWidth: true; Layout.preferredHeight: playerFrame.shown ? 92 : 0 }
                }

                // ---- 播放条 ----
                Item {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 92
                    Rectangle {
                        id: playerFrame
                        readonly property bool shown: !win.focusMode && (win.page !== 2 || writePage.playerMode === "full")
                        width: parent.width
                        height: 92
                        color: Theme.surface0
                        radius: win.r
                        // 只留右下角圆角; 侧栏收起时左下角也圆
                        Rectangle { width: parent.width; height: parent.radius; color: parent.color }
                        Rectangle { width: parent.radius; height: win.navCollapsed ? parent.radius : parent.height; color: parent.color }
                        Rectangle { width: parent.width; height: 1; color: Theme.border }
                        PlayerBar {
                            width: parent.width
                            height: 92
                            collapsible: win.page === 2
                            onCollapse: writer.setLayout("player", "mini")
                        }
                    }
                    // 收起时连同压在顶边外 9px 的进度条一起滑出窗口底边
                    SlideToggle { target: playerFrame; shown: playerFrame.shown; vertical: true; distance: 92 + 9 }
                }
            }

            // ---- 侧栏 ---- 叠在内容区上面, 收起时向左滑出
            NavPane {
                id: nav
                height: parent.height
                radius: win.r
                page: win.page
                onNavigate: p => win.page = p
                onOpenAbout: about.open()
                onAddFolder: folderPicker.open()
            }
            SlideToggle { target: nav; shown: !win.navCollapsed; distance: -nav.width }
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

    component HeaderText: Text {
        color: Theme.textFaint
        font.pixelSize: 11
        elide: Text.ElideRight
    }
}
