// 平移收起与展开 (侧栏, 播放条): 位移与透明度用 Animator 在渲染线程上跑, 每帧不重新布局, 主线程忙时也不掉帧;
// 收起的动画结束后 target 不可见, 不再参与绘制
import QtQuick

Item {
    id: s
    required property Item target
    property bool shown: true
    property bool vertical: false
    property real distance: 0 // 收起时的位移, 负数向左 / 向上

    function run() {
        if (shown)
            target.visible = true;
        const to = shown ? 0 : distance;
        if (vertical) { my.to = to; my.restart(); } else { mx.to = to; mx.restart(); }
        fade.to = shown ? 1 : 0;
        fade.restart();
    }
    onShownChanged: run()
    Component.onCompleted: {
        target.visible = shown;
        target.opacity = shown ? 1 : 0;
        if (vertical) target.y = shown ? 0 : distance; else target.x = shown ? 0 : distance;
    }

    XAnimator { id: mx; target: s.target; duration: Theme.durMed; easing.type: Easing.OutCubic }
    YAnimator { id: my; target: s.target; duration: Theme.durMed; easing.type: Easing.OutCubic }
    OpacityAnimator {
        id: fade
        target: s.target
        duration: Theme.durMed
        easing.type: Easing.OutCubic
        onFinished: if (!s.shown) s.target.visible = false
    }
}
