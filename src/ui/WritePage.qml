// 写作页: 左边文件树 (底部可放迷你播放器), 中间标签栏与编辑区 (WriteView, 第一次显示时才建), 底部状态;
// 新建文章, 发布与 "更多" 菜单放在标题栏 (WriteTools). 文件树与预览的宽度可拖, 和播放器形态一起记在 write.json;
// 专注模式由主窗口收起侧栏, 标题栏与播放条, 这里再收起文件树与标签栏
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Shapes
import HxUi as Hx

Item {
    id: page
    property bool shown: false          // 当前是写作页
    property bool focusMode: false
    property bool showTree: true
    property bool showPreview: true
    property bool exactOn: false
    property real bottomRadius: 0       // 播放条收起后贴着窗口底边, 文件树的左下角跟窗口一样圆
    signal toggleFocus()
    signal openSettings()
    signal pickRepo()

    // full: 主窗口底部的完整播放条; mini: 文件树下方的迷你播放器; hidden: 不显示
    readonly property string playerMode: writer.layout.player || "full"
    readonly property int treeWidth: Math.max(160, Math.min(writer.layout.tree || 246, 520, width - 560))
    readonly property var menuItems: [
        { id: "daily", text: "新建日报", key: "Ctrl+Alt+D" },
        { id: "tree", text: "文件树", key: "Ctrl+B", on: showTree },
        { id: "preview", text: "预览", key: "Ctrl+Shift+V", on: showPreview },
        { id: "exact", text: "精确预览 (dev server)", on: exactOn },
        { id: "vscode", text: "在 VSCode 中打开", key: "Ctrl+Alt+O" },
        { id: "focus", text: "专注模式", key: "F11" },
        { id: "player-mini", text: "迷你播放器 (左下)", on: playerMode === "mini" },
        { id: "player-hidden", text: "隐藏播放器", on: playerMode === "hidden" },
        { id: "settings", text: "写作设置" }
    ].filter(m => m.id !== "exact" || writer.hasExact)

    readonly property var doc: writer.doc
    readonly property bool hasDoc: !!doc.active
    // 第一次切到写作页且换页动画放完后才建 WebEngineView: QtWebEngine 加载与 Chromium 启动会卡住主线程,
    // 之前编辑区显示底色占位
    property bool started: false
    onShownChanged: if (shown && !started) startLater.restart()
    Timer { id: startLater; interval: Hx.Theme.durBase + 34; onTriggered: if (page.shown) page.started = true }

    function newDaily() {
        const k = writer.kinds.find(x => !x.askTitle);
        if (k) writer.create(k.id, "");
        else newDlg.ask("");
    }
    function newArticle(kind) { newDlg.ask(kind || ""); }
    function togglePreview() {
        showPreview = !showPreview;
        if (!showPreview) exactOn = false;
        writer.command({ type: "preview", on: showPreview });
    }
    function toggleExact() {
        exactOn = !exactOn;
        if (exactOn) showPreview = true;
        writer.command({ type: "exact", on: exactOn });
    }
    function openPublish() {
        writer.command({ type: "save" });
        publishDlg.open();
    }
    // 再选一次当前形态就回到完整播放条
    function setPlayer(mode) { writer.setLayout("player", mode === playerMode ? "full" : mode); }
    function run(name) {
        switch (name) {
        case "exact": toggleExact(); break;
        case "settings": openSettings(); break;
        case "player-mini": setPlayer("mini"); break;
        case "player-hidden": setPlayer("hidden"); break;
        case "daily": newDaily(); break;
        case "new": newArticle(); break;
        case "vscode": writer.command({ type: "vscode" }); break;
        case "publish": openPublish(); break;
        case "tree": showTree = !showTree; break;
        case "preview": togglePreview(); break;
        case "focus": toggleFocus(); break;
        case "escape": if (focusMode) toggleFocus(); break;
        }
    }

    onFocusModeChanged: writer.command({ type: "focus", on: focusMode })

    Connections {
        target: writer
        function onShortcutPressed(name) { if (page.shown) page.run(name); }
        function onAskTitle(kind) { page.newArticle(kind); }
    }
    // 编辑器没焦点时 (点了文件树, 按钮) 快捷键走这里; 有焦点时网页把按键交回 writer.shortcut
    Shortcut { enabled: page.shown; sequence: "Ctrl+Alt+D"; onActivated: page.run("daily") }
    Shortcut { enabled: page.shown; sequence: "Ctrl+Alt+N"; onActivated: page.run("new") }
    Shortcut { enabled: page.shown; sequence: "Ctrl+Alt+O"; onActivated: page.run("vscode") }
    Shortcut { enabled: page.shown; sequence: "Ctrl+Alt+P"; onActivated: page.run("publish") }
    Shortcut { enabled: page.shown; sequence: "Ctrl+B"; onActivated: page.run("tree") }
    Shortcut { enabled: page.shown; sequence: "Ctrl+Shift+V"; onActivated: page.run("preview") }
    Shortcut { enabled: page.shown; sequence: "F11"; onActivated: page.run("focus") }

    NewPostDialog { id: newDlg }
    PublishDialog { id: publishDlg }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle { visible: !page.focusMode; Layout.fillWidth: true; height: 1; color: Hx.Theme.border }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ---- 文件树 ----
            // 底色沿用 VSCode 主题的 sideBar.background, 没有时透明, 同主窗口
            Rectangle {
                visible: page.showTree && !page.focusMode
                Layout.preferredWidth: splitter.dragging ? splitter.width0 : page.treeWidth
                Layout.fillHeight: true
                bottomLeftRadius: page.bottomRadius
                color: writer.look.colors && writer.look.colors["sideBar.background"] ? writer.look.colors["sideBar.background"] : "transparent"
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0
                    WriteTree {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.leftMargin: 10
                        Layout.topMargin: 8
                        active: page.doc.active || ""
                        onOpenFile: rel => writer.command({ type: "open", rel: rel })
                    }
                    MiniPlayer {
                        visible: page.playerMode === "mini"
                        Layout.fillWidth: true
                        onExpand: writer.setLayout("player", "full")
                        onHide: writer.setLayout("player", "hidden")
                    }
                }
            }
            // 分隔条: 1px 线, 两侧各 4px 可拖; 松手才写 write.json
            Rectangle {
                id: splitter
                property bool dragging: false
                property real width0: 0
                visible: page.showTree && !page.focusMode
                z: 1
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: dragging || grip.containsMouse ? Hx.Theme.brand : Hx.Theme.border
                Behavior on color { ColorAnimation { duration: Hx.Theme.durFast } }
                MouseArea {
                    id: grip
                    property real startX: 0
                    anchors.fill: parent
                    anchors.leftMargin: -4
                    anchors.rightMargin: -4
                    hoverEnabled: true
                    cursorShape: Qt.SplitHCursor
                    onPressed: e => {
                        startX = mapToItem(page, e.x, 0).x;
                        splitter.width0 = page.treeWidth;
                        splitter.dragging = true;
                    }
                    onPositionChanged: e => {
                        if (!splitter.dragging) return;
                        const w = page.treeWidth + mapToItem(page, e.x, 0).x - startX;
                        splitter.width0 = Math.round(Math.max(160, Math.min(w, 520, page.width - 560)));
                    }
                    onReleased: {
                        writer.setLayout("tree", splitter.width0);
                        splitter.dragging = false;
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // ---- 标签栏 ----
                ListView {
                    id: tabs
                    visible: !page.focusMode && count > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: 44
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    orientation: ListView.Horizontal
                    spacing: 4
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: writer.tabs
                    delegate: Rectangle {
                        id: tab
                        required property var modelData
                        readonly property bool on: modelData.rel === page.doc.active
                        y: (ListView.view.height - height) / 2
                        width: Math.min(tabRow.implicitWidth + 20, 240)
                        height: 32
                        radius: Hx.Theme.radiusSm
                        color: on ? Hx.Theme.brandSoft : (tabHover.hovered ? Hx.Theme.hover : "transparent")
                        Behavior on color { ColorAnimation { duration: Hx.Theme.durFast } }
                        // 当前标签底部的主色横条, 同侧栏的竖条
                        Rectangle {
                            width: tab.on ? parent.width * 0.4 : 0
                            height: 2
                            radius: 1
                            anchors.bottom: parent.bottom
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: Hx.Theme.brand
                            Behavior on width { NumberAnimation { duration: Hx.Theme.durFast; easing.type: Easing.OutCubic } }
                        }
                        HoverHandler { id: tabHover }
                        MouseArea {
                            id: tabArea
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                            cursorShape: Qt.PointingHandCursor
                            onClicked: e => writer.command({ type: e.button === Qt.MiddleButton ? "close" : "activate", rel: tab.modelData.rel })
                        }
                        RowLayout {
                            id: tabRow
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 4
                            spacing: 6
                            Shape {
                                Layout.preferredWidth: 14
                                Layout.preferredHeight: 14
                                preferredRendererType: Shape.CurveRenderer
                                ShapePath {
                                    strokeWidth: -1
                                    fillColor: tab.on ? Hx.Theme.brand : Hx.Theme.textFaint
                                    scale: Qt.size(14 / 24, 14 / 24)
                                    PathSvg { path: tab.modelData.image ? Theme.icon.image : Theme.icon.doc }
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                text: tab.modelData.name
                                // Git 状态色, 同文件树与 VSCode 的标签
                                readonly property string mark: (writer.git.files || {})[tab.modelData.rel] || ""
                                color: mark !== "" ? writer.git.colors[mark] : tab.on || tabHover.hovered ? Hx.Theme.foreground : Hx.Theme.mutedForeground
                                font.pixelSize: 12
                                elide: Text.ElideMiddle
                            }
                            // 未保存时是金色圆点, 悬停变成关闭
                            Item {
                                Layout.preferredWidth: 22
                                Layout.preferredHeight: 22
                                Rectangle {
                                    visible: tab.modelData.dirty && !tabHover.hovered
                                    anchors.centerIn: parent
                                    width: 8; height: 8; radius: 4
                                    color: Hx.Theme.warning
                                }
                                Hx.IconButton {
                                    anchors.centerIn: parent
                                    visible: !tab.modelData.dirty || tabHover.hovered
                                    opacity: tab.on || tabHover.hovered ? 1 : 0.5
                                    size: 22
                                    iconSize: 12
                                    iconName: "x"
                                    tip: "关闭 (Ctrl+W)"
                                    onClicked: writer.command({ type: "close", rel: tab.modelData.rel })
                                }
                            }
                        }
                    }
                }

                // ---- 外部改动 ----
                Rectangle {
                    visible: !!page.doc.conflict
                    Layout.fillWidth: true
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    Layout.bottomMargin: 6
                    implicitHeight: 40
                    radius: Hx.Theme.radiusLg
                    color: Qt.rgba(1, 196 / 255, 64 / 255, 0.1)
                    border.color: Qt.rgba(1, 196 / 255, 64 / 255, 0.35)
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 6
                        spacing: 8
                        Shape {
                            Layout.preferredWidth: 16
                            Layout.preferredHeight: 16
                            preferredRendererType: Shape.CurveRenderer
                            ShapePath { strokeWidth: -1; fillColor: Hx.Theme.warning; scale: Qt.size(16 / 24, 16 / 24); PathSvg { path: Theme.icon.warning } }
                        }
                        Text { Layout.fillWidth: true; text: "文件在外部被修改过"; color: Hx.Theme.warning; font.pixelSize: 13 }
                        Hx.Button { size: "sm"; text: "载入磁盘上的版本"; onClicked: writer.command({ type: "reload" }) }
                        Hx.Button { size: "sm"; kind: "soft"; text: "用这里的覆盖"; onClicked: writer.command({ type: "overwrite" }) }
                    }
                }

                // ---- 编辑区 ----
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Loader {
                        id: view
                        anchors.fill: parent
                        active: page.started && writer.webDir !== ""
                        asynchronous: true
                        source: "WriteView.qml"
                        // 不在写作页时不画, 也不占合成
                        visible: page.shown
                    }
                    // 没有打开的文档 / 没选仓库 / 还在载入
                    Rectangle {
                        anchors.fill: parent
                        color: Hx.Theme.background
                        visible: !page.hasDoc || !page.doc.ready
                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 12
                            visible: writer.webDir === "" || page.doc.ready || !writer.hasRepo
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: writer.webDir === "" ? "这个版本没有编译写作编辑器" : writer.hasRepo ? "写点什么吧" : "先选博客仓库"
                                color: Hx.Theme.foreground
                                font.pixelSize: 22
                                font.bold: true
                            }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                visible: writer.webDir !== ""
                                text: writer.hasRepo ? "Ctrl+Alt+D 新建今天的日报  ·  Ctrl+Alt+N 新建文章  ·  左边的文件树里打开已有的"
                                                     : "选一个博客的 git 仓库, 文件树, 新建与发布都在它里面"
                                color: Hx.Theme.textFaint
                                font.pixelSize: 12
                            }
                            RowLayout {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.topMargin: 6
                                visible: writer.webDir !== ""
                                spacing: 10
                                Hx.Button { visible: writer.hasRepo; kind: "primary"; iconName: "calendar"; text: "新建日报"; onClicked: page.newDaily() }
                                Hx.Button { visible: writer.hasRepo; iconName: "plus"; text: "新建文章"; onClicked: page.newArticle() }
                                Hx.Button { visible: !writer.hasRepo; kind: "primary"; iconName: "folder"; text: "选择博客仓库"; onClicked: page.pickRepo() }
                            }
                        }
                    }
                }

                // ---- 状态 ----
                Rectangle { visible: !page.focusMode; Layout.fillWidth: true; height: 1; color: Hx.Theme.border }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 28
                    Layout.leftMargin: 14
                    Layout.rightMargin: 14
                    spacing: 16
                    opacity: page.focusMode && !statusHover.hovered ? 0.5 : 1
                    Behavior on opacity { NumberAnimation { duration: Hx.Theme.durFast } }
                    HoverHandler { id: statusHover }
                    Text { Layout.fillWidth: true; text: page.doc.active || ""; color: Hx.Theme.textFaint; font.pixelSize: 11; elide: Text.ElideMiddle }
                    Text {
                        visible: page.exactOn
                        readonly property var st: writer.exact
                        text: st.phase === "starting" ? "精确预览启动中…" : st.phase === "failed" ? "精确预览失败: " + (st.log || "").split("\n").filter(x => x).slice(-1)[0] : st.phase === "ready" ? "精确预览 " + st.url : ""
                        color: st.phase === "failed" ? Hx.Theme.destructive : Hx.Theme.textFaint
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.maximumWidth: 360
                    }
                    FocusTimer { visible: page.focusMode && writer.timer; running: visible }
                    Text { visible: page.hasDoc && !!page.doc.image; text: page.doc.image || ""; color: Hx.Theme.mutedForeground; font.pixelSize: 11; font.features: { "tnum": 1 } }
                    Text { visible: page.hasDoc && page.doc.words >= 0; text: page.doc.words + " 字"; color: Hx.Theme.mutedForeground; font.pixelSize: 11 }
                    Text { visible: page.hasDoc && !!page.doc.line; text: "行 " + page.doc.line + ", 列 " + page.doc.column; color: Hx.Theme.textFaint; font.pixelSize: 11; font.features: { "tnum": 1 } }
                }
            }
        }
    }

    // 专注计时: 进入专注模式时从 0 起
    component FocusTimer: RowLayout {
        id: ft
        property bool running: false
        property int secs: 0
        spacing: 4
        onRunningChanged: secs = 0
        Timer { running: ft.running; interval: 1000; repeat: true; onTriggered: ft.secs += 1 }
        Shape {
            Layout.preferredWidth: 14
            Layout.preferredHeight: 14
            preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeWidth: -1; fillColor: Hx.Theme.brand; scale: Qt.size(14 / 24, 14 / 24); PathSvg { path: Theme.icon.timer } }
        }
        Text {
            text: String(Math.floor(ft.secs / 60)).padStart(2, "0") + ":" + String(ft.secs % 60).padStart(2, "0")
            color: Hx.Theme.brand
            font.pixelSize: 11
            font.features: { "tnum": 1 }
        }
    }
}
