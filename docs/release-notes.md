HXLoLi Studio 1.5.0: 灵动岛上显示正在唱的歌词

**下载**: 下面的 `HXLoLi_Studio-1.5.0-x86_64.AppImage`, `chmod +x` 后直接运行, 可用同页的 `SHA256SUMS` 校验. 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

1.3.7 起可以在设置里检查更新直接升级

- 单实例套接字新命令 `lyrics watch`: 连着不断, 每换一句推一行当前歌词 `{title, prev, line, next, translation}`; HX-Island 的音乐页据此在岛上显示歌词, 桌面歌词隐藏时也有
- 歌词行由当前 ASS 按博客朴素歌词的规则还原, 只在下一句开始时醒一次, 暂停不醒

详见 [CHANGELOG](https://github.com/HengXin666/HXLoLi-Studio/blob/main/CHANGELOG.md)
