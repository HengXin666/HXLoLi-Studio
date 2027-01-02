// 正在播放标记: 三根底边对齐的条; 播放时高度是低, 中, 高三段的实时电平, 暂停时停成静止的暗条
import QtQuick
import HxUi as Hx

Item {
    id: np
    property bool playing: false
    // 0..1, 由播放器约每 100 ms 更新一次; 不加过渡动画, 否则每个 vsync 都要重画
    property var levels: []
    readonly property var rest: [0.3, 0.65, 0.45]

    implicitWidth: 13
    implicitHeight: 14

    Repeater {
        model: 3
        Rectangle {
            required property int index
            x: index * 5
            width: 3
            radius: 1.5
            anchors.bottom: parent.bottom
            color: Hx.Theme.brand
            opacity: np.playing ? 1 : 0.5
            height: 3 + 11 * (np.playing ? (np.levels[index] ?? 0) : np.rest[index])
        }
    }
}
