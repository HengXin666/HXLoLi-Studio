// 关于: 版本, 说明, 相关仓库与博客的链接
import QtQuick
import QtQuick.Layouts
import HxUi as Hx

Hx.Dialog {
    id: about
    dialogWidth: 440

    readonly property var links: [
        { t: "HXLoLi-Studio", d: "本程序的源码", u: "https://github.com/HengXin666/HXLoLi-Studio" },
        { t: "HXLoLi 博客", d: "km.woa.qzz.io", u: "https://km.woa.qzz.io" },
        { t: "HXLoLi-Music", d: "曲库: 音频, 歌词, 字体与 ASS 特效", u: "https://github.com/HengXin666/HXLoLi-Music" },
        { t: "HX-Music", d: "浮窗交互的来源", u: "https://github.com/HengXin666/HX-Music" },
        { t: "Heng_Xin", d: "作者的 GitHub", u: "https://github.com/HengXin666" }
    ]

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 14
        RowLayout {
            spacing: 14
            Image {
                source: "qrc:/icons/hxloli-studio.png"
                sourceSize: Qt.size(128, 128)
                Layout.preferredWidth: 64
                Layout.preferredHeight: 64
            }
            ColumnLayout {
                spacing: 2
                Text { text: Qt.application.displayName; color: Hx.Theme.foreground; font.pixelSize: 20; font.bold: true }
                Text { text: "版本 " + app.version; color: Hx.Theme.textFaint; font.pixelSize: 12 }
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "写博客日报与文章, 实时预览, 一键发布; 播放博客曲库与本地歌曲; 桌面歌词用与博客同一份 libass 渲染, 钉在选定的显示器上, 透明置顶, 锁定后点击穿透."
            color: Hx.Theme.mutedForeground
            font.pixelSize: 13
            lineHeight: 1.3
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Hx.Theme.border }
        Repeater {
            model: about.links
            delegate: Rectangle {
                id: link
                required property var modelData
                Layout.fillWidth: true
                height: 46
                radius: Hx.Theme.radiusLg
                color: linkArea.containsMouse ? Hx.Theme.hover : "transparent"
                // 文字靠左, 外链图标钉在右边并垂直居中: 每行图标在同一列
                Column {
                    anchors.left: parent.left
                    anchors.right: arrow.left
                    anchors.leftMargin: 12
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 1
                    Text { text: link.modelData.t; color: linkArea.containsMouse ? Hx.Theme.brand : Hx.Theme.foreground; font.pixelSize: 14 }
                    Text { text: link.modelData.d; color: Hx.Theme.textFaint; font.pixelSize: 11 }
                }
                Hx.IconButton {
                    id: arrow
                    anchors.right: parent.right
                    anchors.rightMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    size: 20
                    iconSize: 16
                    enabled: false
                    opacity: linkArea.containsMouse ? 1 : 0.5
                    iconName: "external-link"
                }
                MouseArea {
                    id: linkArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: Qt.openUrlExternally(link.modelData.u)
                }
            }
        }
    }
}
