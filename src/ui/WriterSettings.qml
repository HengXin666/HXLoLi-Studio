// 设置页的写作一组 (HX SettingsGroup): 博客仓库, 沿用 VSCode 编辑器设置, 默认字号与换行, 专注计时, snippets, write.json
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import HxUi as Hx

Hx.SettingsGroup {
    title: "写作"

    Hx.SettingRow {
        title: "博客仓库"
        text: writer.repo !== "" ? writer.repo.replace(/^\/home\/[^/]+/, "~") : "还没选"
        Hx.Button { size: "sm"; iconName: "folder"; text: "选择…"; onClicked: ApplicationWindow.window.pickRepo() }
    }
    Hx.SettingRow {
        title: "沿用 VSCode 编辑器设置"
        text: writer.vscodeStatus
        Hx.ToggleSwitch { checked: writer.followVscode; onToggled: writer.followVscode = checked }
    }
    Hx.SettingRow {
        visible: writer.followVscode
        title: "VSCode 设置文件"
        text: "读 editor.fontFamily, fontSize, lineHeight, fontLigatures, tabSize, wordWrap, cursorStyle 等, 以及 [markdown] 里的覆盖"
        Hx.TextField {
            Layout.preferredWidth: 320
            size: "sm"
            text: writer.vscodeSettings
            onEditingFinished: writer.vscodeSettings = text
        }
    }
    Hx.SettingRow {
        title: "默认字号"
        text: "VSCode 设置里没写字号, 或没沿用时用这个"
        Hx.IconButton { size: 28; iconSize: 14; iconName: "minus"; tip: "小一号"; onClicked: writer.fontSize = writer.fontSize - 1 }
        Text { text: writer.fontSize + " px"; color: Hx.Theme.foreground; font.pixelSize: 13; Layout.preferredWidth: 52; horizontalAlignment: Text.AlignHCenter }
        Hx.IconButton { size: 28; iconSize: 14; iconName: "plus"; tip: "大一号"; onClicked: writer.fontSize = writer.fontSize + 1 }
    }
    Hx.SettingRow {
        title: "自动换行"
        text: "VSCode 设置里没写 wordWrap, 或没沿用时用这个"
        Hx.ToggleSwitch { checked: writer.wordWrap; onToggled: writer.wordWrap = checked }
    }
    Hx.SettingRow {
        title: "专注计时"
        text: "专注模式里在底栏显示用时"
        Hx.ToggleSwitch { checked: writer.timer; onToggled: writer.timer = checked }
    }
    Hx.SettingRow {
        title: "输入前缀时提示 snippets"
        Hx.ToggleSwitch { checked: writer.snippetSuggest; onToggled: writer.snippetSuggest = checked }
    }
    Hx.SettingRow {
        title: "也读取 VSCode 的 snippets"
        text: "VSCode 用户目录里的 markdown.json, mdx.json 与 *.code-snippets"
        Hx.ToggleSwitch { checked: writer.snippetVscode; onToggled: writer.snippetVscode = checked }
    }
    Hx.SettingRow {
        title: "高级配置"
        text: "profile, 内容类型, 模板, 预览, 发布与外部编辑器在 " + writer.configFile.replace(/^\/home\/[^/]+/, "~") + ", 改完回到本窗口即生效"
        Hx.Button { size: "sm"; iconName: "code"; text: "打开 write.json"; onClicked: writer.openConfigFile() }
        Hx.Button { size: "sm"; iconName: "refresh-cw"; text: "恢复默认"; tip: "保留仓库路径"; onClicked: writer.resetConfig() }
    }
}
