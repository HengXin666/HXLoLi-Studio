// 近 30 秒的折线图: values 每秒一个点, 只在数据变化时重画
import QtQuick
import HxUi as Hx

Canvas {
    id: cv
    property var values: []
    property color stroke: Hx.Theme.brand
    property real maxValue: 0 // 0 表示按数据自动
    implicitHeight: 64
    onValuesChanged: requestPaint()
    onWidthChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();
        const n = values.length;
        if (n < 2)
            return;
        let top = maxValue;
        for (let i = 0; i < n; ++i)
            top = Math.max(top, values[i]);
        top = Math.max(top * 1.15, 1e-6);
        const dx = width / 29; // 30 个点占满宽度, 新的在右
        const x0 = width - dx * (n - 1);
        ctx.beginPath();
        for (let i = 0; i < n; ++i) {
            const x = x0 + dx * i, y = height - 2 - (height - 4) * values[i] / top;
            if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
        }
        ctx.lineWidth = 2;
        ctx.strokeStyle = stroke;
        ctx.stroke();
        ctx.lineTo(width, height);
        ctx.lineTo(x0, height);
        ctx.closePath();
        ctx.fillStyle = Qt.rgba(stroke.r, stroke.g, stroke.b, 0.12);
        ctx.fill();
    }
}
