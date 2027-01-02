// 截图模式: HXDL_SHOT_DIR=<目录> 时主窗口出来后按暗色与亮色各拍曲库页与设置页, 存成 <主题>-<页>.png 后退出;
// 只给 CI 的离屏冒烟用 (PR 里前后对比的截图), 平时不建
#pragma once

class QQmlApplicationEngine;

namespace hxdl {

// 没设 HXDL_SHOT_DIR 时什么也不做, 返回 false
bool startShots(QQmlApplicationEngine *engine);

} // namespace hxdl
