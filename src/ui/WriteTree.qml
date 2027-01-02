// 写作页左侧的文件树: 配置里的目录, 展开时才列子项 (writer.list, 文档与图片), 打开的文档跟着展开并高亮;
// 右键新建文件, 新建文件夹, 原地重命名, 删除 (进回收站); 行的颜色与图标沿用 VSCode 主题 (writer.look), 没有时用主窗口配色;
// Git 状态同 VSCode: 名字上色, 文件右侧字母, 含改动的文件夹带圆点, 被忽略的变暗 (writer.git);
// 悬停图片在右侧出缩略图; 改名后按 VSCode 的 markdown.updateLinksOnFileMove 问要不要改链接
import QtQuick
import QtQuick.Controls.Basic
import HxUi as Hx

ListView {
    id: tree
    property string active: ""
    signal openFile(string rel)

    readonly property var vs: writer.look.colors || ({})
    function vsColor(key, fallback) { return vs[key] !== undefined ? vs[key] : fallback; }
    // 这一行的 Git 字母 (M A R U D ! I), 没有改动时为空
    function gitMark(rel, dir) {
        const g = writer.git;
        if (!g.files)
            return "";
        const own = dir ? g.dirs[rel] : g.files[rel];
        if (own)
            return own;
        for (const d in g.under)
            if (rel === d || rel.startsWith(d + "/"))
                return g.under[d];
        return "";
    }

    clip: true
    spacing: 1
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
    model: ListModel { id: rows }

    function indexOf(rel) {
        for (let i = 0; i < rows.count; ++i)
            if (rows.get(i).rel === rel)
                return i;
        return -1;
    }
    function row(it, depth) {
        return { name: it.name, rel: it.rel, dir: it.dir, depth: depth, open: false, renaming: false, draft: "" };
    }
    function reload() {
        const opened = [];
        for (let i = 0; i < rows.count; ++i)
            if (rows.get(i).open)
                opened.push(rows.get(i).rel);
        rows.clear();
        for (const it of writer.list(""))
            rows.append(row(it, 0));
        for (const rel of opened) {
            const i = indexOf(rel);
            if (i >= 0)
                expand(i);
        }
    }
    function expand(i) {
        const r = rows.get(i);
        if (!r.dir || r.open)
            return;
        r.open = true;
        let at = i + 1;
        for (const it of writer.list(r.rel))
            rows.insert(at++, row(it, r.depth + 1));
    }
    function collapse(i) {
        const r = rows.get(i);
        r.open = false;
        let n = 0;
        while (i + 1 + n < rows.count && rows.get(i + 1 + n).depth > r.depth)
            ++n;
        if (n)
            rows.remove(i + 1, n);
    }
    // 展开到 rel 所在的目录
    function reveal(rel) {
        const parts = rel.split("/");
        for (let k = 1; k < parts.length; ++k) {
            const i = indexOf(parts.slice(0, k).join("/"));
            if (i >= 0)
                expand(i);
        }
        const at = indexOf(rel);
        if (at >= 0)
            positionViewAtIndex(at, ListView.Contain);
    }

    // ---- 右键操作 ----
    // 菜单打开时针对的行
    property int target: -1
    readonly property var actions: target < 0 ? [] : rows.get(target).depth === 0 ? ["newFile", "newDir"] : ["newFile", "newDir", "rename", "remove"]
    readonly property var labels: ({ newFile: "新建文件", newDir: "新建文件夹", rename: "重命名", remove: "删除" })

    function openMenu(i, item, x, y) {
        target = i;
        const p = item.mapToItem(tree, x, y);
        menu.x = Math.min(p.x, tree.width - menu.width - 4);
        menu.y = p.y;
        menu.open();
    }
    function run(action) {
        const r = rows.get(target);
        if (action === "rename") {
            r.draft = r.name;
            r.renaming = true;
        } else if (action === "remove") {
            confirm.ask(r.rel, r.dir);
        } else {
            startNew(target, action === "newDir");
        }
    }
    // 新建: 在目标目录 (文件则是它所在目录) 的第一行插一个空的输入行, 回车才落盘
    function startNew(i, dir) {
        let parent = rows.get(i);
        if (!parent.dir)
            for (let k = i - 1; k >= 0; --k)
                if (rows.get(k).depth < parent.depth) { i = k; parent = rows.get(k); break; }
        expand(i);
        rows.insert(i + 1, { name: "", rel: parent.rel + "/", dir: dir, depth: parent.depth + 1, open: false, renaming: true, draft: "" });
        positionViewAtIndex(i + 1, ListView.Contain);
    }
    function finishEdit(i, text) {
        const r = rows.get(i);
        const fresh = r.rel.endsWith("/");
        const name = text.trim();
        if (name === "" || (!fresh && name === r.name)) {
            cancelEdit(i);
            return;
        }
        const res = fresh ? writer.createEntry(r.rel.slice(0, -1), name, r.dir) : writer.renameEntry(r.rel, name);
        if (res.error) {
            r.renaming = false; // writer 已经弹了提示; 重新进入输入框让用户改
            r.draft = name;
            r.renaming = true;
            return;
        }
        r.renaming = false;
        refreshAround(res.rel);
    }
    function cancelEdit(i) {
        const r = rows.get(i);
        if (r.rel.endsWith("/"))
            rows.remove(i);
        else
            r.renaming = false;
    }
    // 重列整棵树并保留展开状态, 再定位到 rel
    function refreshAround(rel) {
        reload();
        if (rel)
            reveal(rel);
    }

    // ---- 悬停图片 ----
    function isImage(name) { return /\.(png|jpe?g|gif|webp|svg|avif|bmp|ico)$/i.test(name); }
    function hoverRow(item, rel, on) {
        if (on)
            hoverCard.show(rel, item.mapToItem(tree, 0, 0).y, tree.width + 6);
        else if (hoverCard.rel === rel)
            hoverCard.hide();
    }
    ImageHoverCard { id: hoverCard }

    Component.onCompleted: reload()
    onActiveChanged: if (active !== "") reveal(active)
    Connections {
        target: writer
        function onConfigChanged() { tree.reload(); if (tree.active !== "") tree.reveal(tree.active); }
        function onTreeChanged() { tree.reload(); }
        function onAskRelink(from, to, links, docs) {
            relinkAsk.from = from;
            relinkAsk.to = to;
            relinkAsk.text = docs + " 篇文档里有 " + links + " 处链接指向 " + from + ", 改成指向 " + to + "?";
            relinkAsk.open();
        }
    }

    OptionMenu {
        id: menu
        width: 148
        current: -1
        options: tree.actions.map(a => tree.labels[a])
        dangerIndex: tree.actions.indexOf("remove")
        // 菜单关上后再动手: 关菜单会把焦点还给之前的控件, 先建的输入框会被抢走焦点
        property string chosen: ""
        onPicked: i => chosen = tree.actions[i]
        onClosed: if (chosen !== "") { const a = chosen; chosen = ""; tree.run(a); }
    }
    Hx.ConfirmDialog {
        id: confirm
        property string rel: ""
        function ask(r, dir) {
            rel = r;
            title = dir ? "删除文件夹?" : "删除文件?";
            text = r + (dir ? " 及其中的全部内容" : "") + " 会被移到回收站";
            open();
        }
        confirmText: "移到回收站"
        danger: true
        onAccepted: { writer.removeEntry(rel); tree.refreshAround(""); }
    }

    Hx.ConfirmDialog {
        id: relinkAsk
        property string from: ""
        property string to: ""
        title: "更新 Markdown 链接?"
        confirmText: "更新链接"
        onAccepted: writer.relink(from, to)
    }

    delegate: NavItem {
        id: item
        required property int index
        required property string name
        required property string rel
        required property bool dir
        required property int depth
        required property bool open
        required property bool renaming
        required property string draft
        readonly property string mark: tree.gitMark(rel, dir)
        readonly property color markColor: mark !== "" ? writer.git.colors[mark] : "transparent"
        width: ListView.view.width - 10
        dense: true
        indent: depth * 14
        text: name
        icon: dir ? (open ? Theme.icon.folderOpen : Theme.icon.folder) : /\.(md|mdx)$/i.test(name) ? Theme.icon.doc : Theme.icon.image
        iconSource: writer.look.icons ? writer.fileIcon(name, dir, open, depth === 0) : ""
        selected: !dir && rel === tree.active
        editing: renaming
        editText: draft
        fillSelected: tree.vsColor("list.activeSelectionBackground", Hx.Theme.brandSoft)
        fillHover: tree.vsColor("list.hoverBackground", Hx.Theme.hover)
        ink: mark !== "" ? markColor : tree.vsColor("sideBar.foreground", Hx.Theme.mutedForeground)
        inkHover: mark !== "" ? markColor : tree.vsColor("list.hoverForeground", Hx.Theme.foreground)
        inkSelected: mark !== "" ? markColor : tree.vsColor("list.activeSelectionForeground", Hx.Theme.brand)
        badge: mark === "" || mark === "I" ? "" : dir ? "●" : mark
        badgeColor: markColor
        onHoveredChanged: if (!dir && tree.isImage(name)) tree.hoverRow(item, rel, hovered)
        onClicked: {
            hoverCard.hide();
            if (!dir)
                tree.openFile(rel);
            else if (open)
                tree.collapse(index);
            else
                tree.expand(index);
        }
        onMenuRequested: (x, y) => tree.openMenu(index, item, x, y)
        onEdited: text => tree.finishEdit(index, text)
        onEditCanceled: tree.cancelEdit(index)
    }

    Text {
        anchors.centerIn: parent
        visible: tree.count === 0
        text: writer.hasRepo ? "这里没有文档" : "还没选博客仓库"
        color: tree.vsColor("sideBar.foreground", Hx.Theme.textFaint)
        font.pixelSize: 12
    }
}
