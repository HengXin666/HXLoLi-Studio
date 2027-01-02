// 文件树悬停图片时的缩略图卡: 缩略图与 宽 × 高 · 大小, 画在树的右侧; 同 ToolTipLite 延迟出现; 颜色沿用 VSCode 的悬停框
import QtQuick
import QtQuick.Controls.Basic
import HxUi as Hx

Popup {
    id: card
    property string rel: ""
    property var info: ({})
    readonly property var vs: writer.look.colors || ({})
    readonly property int boxW: 280
    readonly property int boxH: 220
    // svg 读不出尺寸时按方框画
    readonly property real fit: info.width ? Math.min(1, boxW / info.width, boxH / info.height) : 1
    readonly property int thumbW: info.width ? Math.max(1, Math.round(info.width * fit)) : boxH
    readonly property int thumbH: info.width ? Math.max(1, Math.round(info.height * fit)) : boxH

    function show(r, rowY, at) {
        const i = writer.imageInfo(r);
        if (i.error) {
            hide();
            return;
        }
        info = i;
        rel = r;
        x = at;
        y = rowY - 6;
        open();
    }
    function hide() {
        rel = "";
        close();
    }
    function sizeText(b) {
        if (b < 1024)
            return b + " B";
        if (b < 1024 * 1024)
            return (b / 1024).toFixed(1) + " KB";
        return (b / 1024 / 1024).toFixed(2) + " MB";
    }

    modal: false
    focus: false
    closePolicy: Popup.NoAutoClose
    margins: 8
    padding: 8
    background: Rectangle {
        radius: Hx.Theme.radiusSm
        color: card.vs["editorHoverWidget.background"] || Hx.Theme.card
        border.color: card.vs["editorHoverWidget.border"] || Hx.Theme.border
    }
    contentItem: Column {
        spacing: 6
        Image {
            width: card.thumbW
            height: card.thumbH
            source: card.info.url || ""
            sourceSize.width: card.thumbW
            sourceSize.height: card.thumbH
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            cache: false
        }
        Text {
            text: (card.info.width ? card.info.width + " × " + card.info.height + " · " : "") + card.sizeText(card.info.bytes || 0)
            color: card.vs["editorHoverWidget.foreground"] || Hx.Theme.mutedForeground
            font.pixelSize: 11
        }
    }
    enter: Transition {
        SequentialAnimation {
            PropertyAction { property: "opacity"; value: 0 }
            PauseAnimation { duration: 350 }
            NumberAnimation { property: "opacity"; to: 1; duration: Hx.Theme.durFast }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: 80 } }
}
