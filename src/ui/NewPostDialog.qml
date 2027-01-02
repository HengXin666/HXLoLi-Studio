// 新建文章: 选内容类型, 填标题; 不问标题的类型 (日报) 直接建
import QtQuick
import QtQuick.Controls.Basic as B
import QtQuick.Layouts
import HxUi as Hx

Hx.Dialog {
    id: dlg
    dialogWidth: 440
    property string kind: ""
    readonly property var kinds: writer.kinds
    readonly property int at: Math.max(0, kinds.findIndex(k => k.id === kind))
    readonly property var current: kinds.length ? kinds[at] : null

    function ask(k) {
        const def = kinds.find(x => x.askTitle);
        kind = k || (def ? def.id : (kinds.length ? kinds[0].id : ""));
        titleField.text = "";
        open();
        titleField.forceActiveFocus();
    }
    function accept() {
        if (!current || (current.askTitle && titleField.text.trim() === ""))
            return;
        writer.create(current.id, titleField.text.trim());
        close();
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 14
        Text { text: "新建"; color: Hx.Theme.foreground; font.pixelSize: 17; font.bold: true }
        Hx.SettingRow {
            Layout.fillWidth: true
            title: "类型"
            text: dlg.current && !dlg.current.askTitle ? "标题自动生成, 同一天只有一篇" : ""
            Hx.Button {
                id: kindPill
                text: dlg.current ? dlg.current.label : ""
                iconName: "chevron-down"
                size: "sm"
                onClicked: kindMenu.opened ? kindMenu.close() : kindMenu.popup(this, width - kindMenu.width, height + 4)
                Hx.Menu {
                    id: kindMenu
                    origin: B.Popup.TopRight
                    model: dlg.kinds.map((k, i) => ({ id: k.id, text: k.label, checkable: true, checked: i === dlg.at }))
                    onTriggered: id => dlg.kind = id
                }
            }
        }
        Hx.TextField {
            id: titleField
            Layout.fillWidth: true
            visible: !dlg.current || dlg.current.askTitle
            placeholderText: "标题"
            onAccepted: dlg.accept()
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 10
            Item { Layout.fillWidth: true }
            Hx.Button { text: "取消"; onClicked: dlg.close() }
            Hx.Button {
                text: "新建"
                kind: "primary"
                enabled: !!dlg.current && (!dlg.current.askTitle || titleField.text.trim() !== "")
                onClicked: dlg.accept()
            }
        }
    }
}
