# HXLoLi-Studio TODO

## 已完成 (M4 播放器, feat/player)

- 独立播放器 HXLoLi Studio: QML 主窗口 (博客暗色令牌), 曲库 = 博客 playlist.json (tag 取自 HXLoLi 主线 data/musicCdnVersion.ts) + 本地目录扫描 (同名 .ass / 名.标签.ass, 同名或 cover.* 封面); 远程音频整首下到 ~/.cache/hxloli-studio/audio 再放 (CF 不支持 Range), 本机 HXLoLi-Music 仓库有的直接读盘
- 歌词来源两路: 博客页面 (WebSocket) 与本机播放器, 最后发曲目的那个拥有时钟; 本地 ASS 用同目录字体
- 浮窗照 HX-Music LyricsWindow.qml: 整屏透明 layer surface + 输入掩码, 歌词框在其中拖动/拖边缩放, 拖到别的屏松手即换屏并钉住; 控制条 (上一首 播放 下一首 重播 | 偏移 -0.5 +0.5 锁 | 居中 铺满 关闭), 右键选歌/歌词版本
- 浮窗比整首歌最大裁剪范围大时画布按 0.25 档放大 (最多 3 倍), 歌词跟着框变大且清晰; 不放大时与博客逐像素一致
- 默认 24 fps (同博客 Worker); 托盘: 播放控制, 显示/锁定/层级/显示器, 登录后自启 (--hidden); 单实例, --toggle/--next/--prev/--play/--seek 遥控
- 图标: 看板娘 Q版 (HX-Home wiki/shared/app-icons.md); AppImage: tools/package-appimage.sh (linuxdeploy 收依赖, tools/appimage-prune.py 瘦身并换回系统原件库, appimagetool 打包)

## 未完成 (M4)

- 画布放大后 \1img 贴图的位置未核对 (fork 按 1920x1080 写的)
- 博客页面拥有时钟时, 浮窗上的偏移键只改本机播放器的偏移
- AppImage 在 Arch 上打, 要求 glibc 不旧于打包机

## 已完成 (M3)

- 渲染接入: `add_subdirectory(render)`, 渲染线程按簇合成 1920x1080, 按博客 `assBoundsTimeline` / `assBounds` 裁剪 (外扩 30/10, 只缩不放), 直接画进浮层物理像素缓冲 (HDMI-A-3 缩放 1.7, 1700x238)
- 按簇合成 (`render/RESULTS.md` 第 7 节): 与博客 wasm 13/13 逐字节相同; Bravely You 单核 14.9% -> 9.4% (bench)
- WebSocket 服务 `ws://127.0.0.1:47821`, 协议 v1 (hello/track/state/seek/stop, 回 status), Origin 白名单
- 播放时钟: 扣掉传输延迟, 单调时钟外推, <40 ms 平滑 500 ms, 否则立即对齐
- 加载与缓存 `~/.cache/hxloli-studio`: files/<rel> 每个文件一份 (index.json 记 ETag), tracks/<trackId>/<lyricKey>/fonts; 本地有先用, tag 变了后台条件请求核对; CF -> jsDelivr -> 本机仓库; 大 ASS 走 gzip
- 状态: idle/loading/playing/paused/hidden/error; 暂停, 无字幕, 显示器不在时零唤醒
- 博客侧: issue #250, PR (feat/desk-lyrics-bridge) 「桌面歌词」开关
- 实机 (tools/m3-live.cjs): 暂停截图浮层与博客同一帧一致; 漂移 160 个样本 mean |d| 5.1 ms, max 38.2 ms; CPU Bravely 播放 14-21% 单核, 暂停 0.00%

## 未完成 / 疑点

- 華鳥風月 播放时 CPU 只有 1.7%, 截图 kachou-1 未核对: 可能贴图未到齐或该段无字幕, 需看 `/tmp/hxdl-m3-live/kachou-1-desk.png` 与日志 `[loader] images`
- CPU 播放时 14-21% 单核, 高于设计门槛 10%: libass+blend 3.5-4.5 ms, 裁剪缩放 1.2-1.4 ms; 可选 `--fps 24` (与博客 Worker targetFps 一致)
- 没有单元测试 (crop.cpp 与 TS 同算法, playback_clock)
- 字体渐进加载 (博客先用 default.woff2) 没做: 浮层等字体全到才开画, 首次播放会晚几秒
- 博客偏移同页调整要等 1 s 心跳; playbackRate 取不到 <audio> (不在 DOM), 固定 1
- 音乐 CF 对 Range 回 200 整文件, Chrome 拖进度可能失败 (博客原有问题, 测试里用本机文件回 206 绕过), 应单开 issue
- 托盘没有 "显示/隐藏歌词", 偏移微调; 自启动未做 (M4)

## 下一步

1. 看 kachou-1 截图与 `grep -E "images|loader" /tmp/hxdl-m3.log`, 确认華鳥風月贴图齐了且画面与博客一致
2. 跑 `node tools/m3-live.cjs` 复测, 把截图和 CPU 写进 README
3. 降 CPU: 先试 `--fps 24`, 再看裁剪缩放能否只在包围盒变化时重做
4. 给 crop / playback_clock 加测试
5. 博客 PR 等 CI 结果, 用户真机 Chrome 试开关 (公网页面会弹本机网络权限)

## 使用

```bash
cmake --build build && ./build/hxloli-studio          # 停止: pkill -x hxloli-studio
# 博客开发服务器 http://localhost:3400/HXLoLi/ (停止: pkill -f "start --port 3400"), 播放器面板点「桌面歌词」
```

## 跨仓库待办 (lead 汇总, 2026-12-12)
- 博客 PR 待你验收后再合: #246 歌词重复下载修复, #247 /music 播放页, #249 hx-ai-docs skill + Explainer 组件, #251 桌面歌词桥接; 超级仓库 HengXin666/HXLoLis#8 目录归类.
- #247 合并时 dock 分支的 resize 要走 #246 的 jso.resize 路径.
- 音乐 CDN 不支持 Range 请求, 线上博客无法拖动进度, 需单独开 issue.
- dsh web 重启后新路径才生效; 确认后可删 /tmp/dsh-guard.sh 和兼容软链 HXLoLis/HXLoLi-Music.
- 停开发服务器: :3200 (music-page), :3400 (desk-lyrics 桥接).
