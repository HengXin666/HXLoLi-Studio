// 写作页的编辑区: 一个 WebEngineView 装着 Monaco 与预览 (src/write/web), writer 经 WebChannel 以 hx 交给网页;
// 只有本文件 import QtWebEngine, 写作页第一次打开时才由 Loader 建出来, 之前不起 Chromium 进程
import QtQuick
import QtWebEngine
import QtWebChannel
import HxUi as Hx

WebEngineView {
    id: view
    // 与旧写作窗口同名: localStorage 里记着打开的标签与预览宽度
    WebEngineProfilePrototype { id: proto; storageName: "hxloli-studio-write" }
    backgroundColor: Hx.Theme.background
    settings.localContentCanAccessFileUrls: true
    settings.localContentCanAccessRemoteUrls: true
    settings.javascriptCanAccessClipboard: true
    settings.javascriptCanPaste: true
    webChannel: WebChannel { id: channel }
    // 先定 profile 与桥, 再载入页面
    Component.onCompleted: {
        profile = proto.instance();
        channel.registerObject("hx", writer);
        url = "file://" + writer.webDir + "/index.html";
    }
}
