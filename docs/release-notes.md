HXLoLi Studio 1.4.0: 桌面歌词可以遥控, 灵动岛上能开关

**下载**: 下面的 `HXLoLi_Studio-1.4.0-x86_64.AppImage`, `chmod +x` 后直接运行, 可用同页的 `SHA256SUMS` 校验. 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

1.3.7 起可以在设置里检查更新直接升级

- 桌面歌词可以遥控: 单实例套接字收 `lyrics on|off|toggle` 与 `lyrics?`; 命令行 `--lyrics-on` `--lyrics-off` `--lyrics-toggle` `--lyrics-state`; 托盘的「显示桌面歌词」跟着变
- MPRIS Metadata 带 `hxloli:lyricsShown`, HX-Island 的播放卡据此显示桌面歌词开关

详见 [CHANGELOG](https://github.com/HengXin666/HXLoLi-Studio/blob/main/CHANGELOG.md)
