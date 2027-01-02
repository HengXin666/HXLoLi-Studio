// 发布: 当前文档在独立 worktree 里提交, 推送, 开 PR, 合并, 等部署; 阶段, 链接与日志来自 writer.publishing
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import HxUi as Hx

Hx.Dialog {
    id: dlg
    dialogWidth: 640
    property bool dryRun: false
    readonly property var st: writer.publishing
    readonly property bool running: st.phase === "running"
    property bool started: false

    // 按阶段状态取图标与颜色
    readonly property var marks: ({
        todo: { icon: "circle-dot", color: Hx.Theme.textFaint },
        run: { icon: "loader-circle", color: Hx.Theme.brand },
        ok: { icon: "circle-check", color: Hx.Theme.success },
        skip: { icon: "minus", color: Hx.Theme.textFaint },
        fail: { icon: "circle-x", color: Hx.Theme.destructive }
    })

    onAboutToShow: started = running
    function go() {
        started = true;
        writer.command({ type: "publish", dryRun: dlg.dryRun });
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 12
        RowLayout {
            spacing: 8
            Text { text: "发布"; color: Hx.Theme.foreground; font.pixelSize: 17; font.bold: true }
            Text {
                Layout.fillWidth: true
                text: writer.doc.active || ""
                color: Hx.Theme.textFaint
                font.pixelSize: 12
                elide: Text.ElideMiddle
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: !dlg.started ? writer.mergeHint
                : dlg.st.phase === "done" ? (dlg.st.dryRun ? "试运行完成, 没有推送也没有开 PR" : "完成")
                : dlg.st.phase === "failed" ? dlg.st.error || "失败"
                : writer.mergeHint
            color: dlg.st.phase === "failed" && dlg.started ? Hx.Theme.destructive : Hx.Theme.mutedForeground
            font.pixelSize: 12
        }

        // 阶段: 两列
        GridLayout {
            visible: dlg.started && (dlg.st.stages || []).length > 0
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 24
            rowSpacing: 6
            Repeater {
                model: dlg.started ? dlg.st.stages || [] : []
                delegate: RowLayout {
                    id: stage
                    required property var modelData
                    readonly property var mark: dlg.marks[modelData.status] || dlg.marks.todo
                    Layout.fillWidth: true
                    spacing: 8
                    Hx.Icon { name: stage.mark.icon; size: 16; color: stage.mark.color }
                    Text {
                        Layout.fillWidth: true
                        text: stage.modelData.label
                        color: stage.modelData.status === "todo" || stage.modelData.status === "skip" ? Hx.Theme.textFaint : stage.mark.color === Hx.Theme.textFaint ? Hx.Theme.foreground : stage.mark.color
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }
                }
            }
        }

        // 链接
        RowLayout {
            visible: dlg.started && (!!dlg.st.prUrl || !!dlg.st.liveUrl)
            spacing: 8
            Hx.Button {
                visible: !!dlg.st.prUrl
                size: "sm"
                iconName: "external-link"
                text: "PR"
                onClicked: Qt.openUrlExternally(dlg.st.prUrl)
            }
            Hx.Button {
                visible: !!dlg.st.liveUrl
                size: "sm"
                iconName: "globe"
                text: dlg.st.phase === "done" && !dlg.st.dryRun ? "线上页面" : "上线后的地址"
                tip: dlg.st.liveUrl || ""
                onClicked: Qt.openUrlExternally(dlg.st.liveUrl)
            }
        }

        // 日志
        Rectangle {
            visible: dlg.started
            Layout.fillWidth: true
            Layout.preferredHeight: 200
            radius: Hx.Theme.radiusLg
            color: Hx.Theme.background
            border.color: Hx.Theme.border
            ScrollView {
                id: logView
                anchors.fill: parent
                anchors.margins: 8
                clip: true
                TextArea {
                    readOnly: true
                    text: dlg.st.log || ""
                    color: Hx.Theme.mutedForeground
                    font.pixelSize: 12
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                    selectionColor: Hx.Theme.brandSoft
                    selectedTextColor: Hx.Theme.foreground
                    background: null
                    padding: 0
                    onTextChanged: cursorPosition = length
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 10
            Hx.ToggleSwitch { checked: dlg.dryRun; enabled: !dlg.running; onToggled: dlg.dryRun = checked }
            Text { text: "试运行 (不推送, 不开 PR)"; color: Hx.Theme.mutedForeground; font.pixelSize: 12; Layout.fillWidth: true }
            Hx.Button { visible: dlg.running; text: "取消发布"; onClicked: writer.cancelPublish() }
            Hx.Button { text: "关闭"; onClicked: dlg.close() }
            Hx.Button {
                text: dlg.started && !dlg.running ? "再发布一次" : "开始发布"
                kind: "primary"
                iconName: "send"
                enabled: !dlg.running && !!writer.doc.active
                onClicked: dlg.go()
            }
        }
    }
}
