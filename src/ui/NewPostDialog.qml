// 新建文章: 选内容类型, 填标题; 不问标题的类型 (日报) 直接建
import QtQuick
import QtQuick.Layouts
import HxUi as Hx

HxPopup {
    id: dlg
    width: 440
    property string kind: ""
    readonly property var kinds: writer.kinds
    readonly property int at: Math.max(0, kinds.findIndex(k => k.id === kind))
    readonly property var current: kinds.length ? kinds[at] : null

    function ask(k) {
        const def = kinds.find(x => x.askTitle);
        kind = k || (def ? def.id : (kinds.length ? kinds[0].id : ""));
        title.text = "";
        open();
        title.focusField();
    }
    function accept() {
        if (!current || (current.askTitle && title.text.trim() === ""))
            return;
        writer.create(current.id, title.text.trim());
        close();
    }

    contentItem: ColumnLayout {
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
                onClicked: kindMenu.opened ? kindMenu.close() : kindMenu.open()
                OptionMenu {
                    id: kindMenu
                    y: parent.height + 6
                    x: parent.width - width
                    options: dlg.kinds.map(k => k.label)
                    current: dlg.at
                    onPicked: i => dlg.kind = dlg.kinds[i].id
                }
            }
        }
        FieldBox {
            id: title
            Layout.fillWidth: true
            visible: !dlg.current || dlg.current.askTitle
            placeholder: "标题"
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
                enabled: !!dlg.current && (!dlg.current.askTitle || title.text.trim() !== "")
                onClicked: dlg.accept()
            }
        }
    }
}
