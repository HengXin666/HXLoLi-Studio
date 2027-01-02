// 写作页放在标题栏里的部分: 文档与保存状态, 新建文章, 发布; 其余操作收进 "更多" 下拉
import QtQuick
import QtQuick.Controls.Basic as B
import QtQuick.Layouts
import HxUi as Hx

RowLayout {
    id: tools
    required property var page
    spacing: 6

    Text {
        Layout.fillWidth: true
        text: writer.profileName + (tools.page.doc.saved ? "  ·  " + tools.page.doc.saved : "")
        color: (tools.page.doc.saved || "").startsWith("外部") ? Hx.Theme.warning : Hx.Theme.textFaint
        font.pixelSize: 12
        elide: Text.ElideRight
    }
    Hx.Button { size: "sm"; iconName: "plus"; text: "新建文章"; tip: "Ctrl+Alt+N"; onClicked: tools.page.newArticle() }
    Hx.Button { size: "sm"; kind: "primary"; iconName: "send"; text: "发布"; enabled: tools.page.hasDoc; tip: "Ctrl+Alt+P"; onClicked: tools.page.openPublish() }
    Hx.IconButton {
        Layout.leftMargin: 2
        Layout.rightMargin: 6
        size: 32
        iconSize: 18
        iconName: "ellipsis"
        active: menu.opened
        tip: "更多"
        onClicked: menu.opened ? menu.close() : menu.popup(this, width - menu.width, height + 4)
        // 开关项带勾, 右侧是快捷键
        Hx.Menu {
            id: menu
            origin: B.Popup.TopRight
            model: tools.page.menuItems.map(m => ({ id: m.id, text: m.text, shortcut: m.key || "", checkable: m.on !== undefined, checked: !!m.on }))
            onTriggered: id => tools.page.run(id)
        }
    }
    Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 20; Layout.rightMargin: 4; color: Hx.Theme.border }
}
