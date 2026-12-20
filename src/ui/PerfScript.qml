// 性能脚本 (HXDL_PERF_SCRIPT=1): 曲库有歌后换两轮写作页, 再载入本地歌, 把曲目列表在约 2 秒内滚到底, 然后退出;
// 只由主窗口的 Loader 在设了环境变量时建
import QtQuick

Item {
    id: s
    property var win
    property var list
    property int step: 0
    property real progress: 0
    readonly property bool ready: tracks.count > 0
    // [等多少毫秒, 然后做什么]
    readonly property var steps: [
        [2000, () => s.win.page = 2],
        [3000, () => { perfTrace.shot("write"); s.win.page = 0; }],
        [2000, () => { perfTrace.shot("music"); s.win.page = 2; }],
        [3000, () => s.win.page = 0],
        // 先让本地歌上屏 (旧版启动时已在), 量追加的那一下, 再在同样的长列表上量滚动
        [2000, () => { perfTrace.mark("local", 2500); if (tracks.loadLocal) tracks.loadLocal(); }],
        [3000, () => { perfTrace.mark("scroll", 2500); scroll.start(); }],
        [3500, () => Qt.quit()]
    ]

    function next() {
        if (step >= steps.length) return;
        tick.interval = steps[step][0];
        tick.start();
    }
    onReadyChanged: if (ready && step === 0 && !tick.running) next()
    Component.onCompleted: if (ready) next()

    Timer {
        id: tick
        onTriggered: {
            const act = s.steps[s.step][1];
            s.step += 1;
            act();
            s.next();
        }
    }
    NumberAnimation { id: scroll; target: s; property: "progress"; from: 0; to: 1; duration: 2000; easing.type: Easing.InOutQuad }
    onProgressChanged: list.contentY = list.originY + progress * Math.max(0, list.contentHeight - list.height)
}
