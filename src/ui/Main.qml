// 主窗口: HX-UI-Qt 的 AppWindow (无边圆角窗, 阴影, 边缘缩放, 标题栏与窗口按钮, 内置通知); 左侧 Sidebar 是曲库与分组
// (带封面), 中间由 PageHost 切换曲库, 设置与性能, 写作三页 (淡入并上移, 三页都留着不重建), 底部播放条.
// 关窗只是隐藏, 托盘里还在; 进写作页时侧栏收起, 标题栏左边换成返回音乐与写作页的工具, 播放条按写作页的选择
// 留着, 收成文件树下的迷你播放器或隐藏 (离开写作页恢复); 专注模式再收起标题栏与播放条并全屏.
// 明暗默认跟系统 (设置页可改, 存进 config.json), 品牌色是博客粉
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import HxUi as Hx

Hx.AppWindow {
    id: win
    width: 1160
    height: 740
    minimumWidth: 900
    minimumHeight: 560
    visible: false
    closeHides: true
    // 写作页里的网页很重: 侧栏在渲染线程上平移, 内容区只在换页时排一次版
    sidebarMotion: "overlay"
    showTitleBar: !focusMode
    title: player.current >= 0 ? player.title + " · " + Qt.application.displayName : Qt.application.displayName
    titleText: page === 2 ? "" : page === 1 ? "设置与性能" : player.current >= 0 ? player.title + (player.artist ? "  ·  " + player.artist : "") : ""
    titleSize: Hx.Theme.fontSmall
    titleActions: [
        Hx.IconButton { iconName: "info"; tip: "关于"; onClicked: about.open() }
    ]
    titleLeading: [
        Hx.Button {
            visible: win.page === 2
            size: "sm"
            kind: "ghost"
            iconName: "chevron-left"
            text: "返回音乐"
            tip: "收起写作, 回到曲库"
            onClicked: win.page = 0
        },
        Loader {
            visible: win.page === 2
            active: win.page === 2 && win.writeItem !== null
            Layout.fillWidth: true
            sourceComponent: WriteTools { page: win.writeItem }
        }
    ]

    property int page: 0 // 0 曲库, 1 设置与性能, 2 写作
    property bool focusMode: false
    property int visibilityBeforeFocus: Window.Windowed
    property var writeItem: null
    property var perfItem: null
    property var listView: null
    // 写作页与专注模式只留文件树一条侧栏
    readonly property bool navCollapsed: page === 2 || focusMode
    readonly property bool playerShown: !focusMode && (page !== 2 || (writer.layout.player || "full") === "full")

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
    onNavCollapsedChanged: nav.collapsed = navCollapsed
    Component.onCompleted: {
        Hx.Theme.brandOverride = "#ff88ff";
        Hx.Theme.mode = app.themeMode; // 设置页选过的明暗 (config.json), 默认跟随系统
    }

    // 写作页里空格, Ctrl+方向键归编辑器
    Shortcut { enabled: win.page !== 2; sequence: "Space"; onActivated: player.toggle() }
    Shortcut { enabled: win.page !== 2; sequence: "Ctrl+F"; onActivated: { win.page = 0; if (libraryItem.item) libraryItem.item.focusSearch(); } }
    Shortcut { enabled: win.page !== 2; sequence: "Ctrl+Right"; onActivated: player.next() }
    Shortcut { enabled: win.page !== 2; sequence: "Ctrl+Left"; onActivated: player.prev() }

    // 回到窗口: write.json, VSCode 设置与打开的文件可能在外部改过
    onActiveChanged: if (active && page === 2 && writeItem && writeItem.started) { writer.reload(); writer.command({ type: "refresh" }); }
    Connections {
        target: app
        function onWriterRequested() { win.page = 2; }
    }
    Connections {
        target: writer
        function onToast(text, error) { win.toast(text, error ? "error" : "success"); }
    }

    // 性能页只在看得见时采样
    Binding { target: perf; property: "active"; value: win.visible && win.page === 1 && win.visibility !== Window.Minimized }
    // 列表的正在播放标记只在看得见时算电平
    Binding { target: player.meter; property: "enabled"; value: win.visible && win.page === 0 && win.visibility !== Window.Minimized }

    AboutDialog { id: about }
    FolderPicker { id: folderPicker; onPicked: folder => app.addMusicDir(folder) }
    FolderPicker {
        id: repoPicker
        heading: "选择博客仓库"
        places: (writer.repo, writer.places())
        markIcon: "square-pen"
        describe: path => writer.describeRepo(path)
        onPicked: folder => writer.setRepo(folder)
    }

    sidebar: NavPane {
        id: nav
        page: win.page
        onNavigate: p => win.page = p
        onAddFolder: folderPicker.open()
    }

    Item {
        anchors.fill: parent

        Hx.PageHost {
            id: host
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: playerSlot.top
            // 三页都留着: 写作页的网页与曲目列表不重建
            cacheSize: 3
            order: ["library", "settings", "write"]
            current: order[win.page]
            pages: ({ library: libraryPage, settings: settingsPage, write: writePage })
        }
        // 播放条占的位置, 换页时一次到位; 条本身叠在下面滑动
        Item { id: playerSlot; anchors.bottom: parent.bottom; width: parent.width; height: win.playerShown ? 92 : 0 }

        // ---- 播放条 ----
        Item {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 92
            clip: true
            Rectangle {
                id: playerFrame
                width: parent.width
                height: 92
                color: Hx.Theme.card
                Hx.Divider { width: parent.width; anchors.top: parent.top }
                PlayerBar {
                    width: parent.width
                    height: 92
                    collapsible: win.page === 2
                    onCollapse: writer.setLayout("player", "mini")
                }
                // 收起时连同压在顶边外的进度条一起滑出窗口底边 (渲染线程上的 Animator, 不重排)
                opacity: win.playerShown ? 1 : 0
                y: win.playerShown ? 0 : 92 + 9
                Behavior on y { YAnimator { duration: Hx.Theme.durBase; easing.type: Easing.BezierSpline; easing.bezierCurve: Hx.Theme.easeOut } }
                Behavior on opacity { OpacityAnimator { duration: Hx.Theme.durBase } }
                visible: opacity > 0
            }
        }
    }

    Component {
        id: libraryPage
        LibraryPage {
            id: lib
            shown: win.page === 0
            onAddFolder: folderPicker.open()
            Component.onCompleted: { libraryItem.item = lib; win.listView = lib.list; }
        }
    }
    QtObject { id: libraryItem; property var item: null }
    Component {
        id: settingsPage
        PerfPage { id: perfPage; Component.onCompleted: win.perfItem = perfPage }
    }
    Component {
        id: writePage
        WritePage {
            id: wp
            shown: win.page === 2 && win.visible
            focusMode: win.focusMode
            bottomRadius: win.playerShown ? 0 : Math.max(0, win.cornerRadius - 1)
            onToggleFocus: win.toggleFocus()
            onOpenSettings: { win.page = 1; if (win.perfItem) win.perfItem.showWriter(); }
            onPickRepo: win.pickRepo()
            Component.onCompleted: win.writeItem = wp
        }
    }

    // 性能脚本, 只在 HXDL_PERF_SCRIPT=1 时建
    Loader { active: perfTrace.scripted && win.listView !== null; source: "PerfScript.qml"; onLoaded: { item.win = win; item.list = win.listView; } }
}
