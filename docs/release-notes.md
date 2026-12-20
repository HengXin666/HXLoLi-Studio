HXLoLi Studio 1.3.6: 启动只加载博客曲库, 本地歌用到时才扫; 音乐与写作切换顺滑

**下载**: 下面的 `HXLoLi_Studio-1.3.6-x86_64.AppImage`, `chmod +x` 后直接运行, 可用同页的 `SHA256SUMS` 校验. 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

1.3.5 可以在设置里检查更新直接升级

**性能**

- 启动时只上屏博客曲库, 本地歌在看本地音乐, 搜索或把全部歌曲滚到底时才扫, 扫描结果与小封面缓存起来, 第二次几乎不花时间
- 曲目列表复用行, 本地歌多时滚动更轻
- 第一次在音乐与写作之间切换不再掉帧: 侧栏与播放条只做平移与淡入淡出, 编辑器等动画放完再建

详见 [CHANGELOG](https://github.com/HengXin666/HXLoLi-Studio/blob/main/CHANGELOG.md)
