HXLoLi Studio 1.6.0: 界面换上 HX-UI-Qt 的现代界面

**下载**: 下面的 `HXLoLi_Studio-1.6.0-x86_64.AppImage`, `chmod +x` 后直接运行, 可用同页的 `SHA256SUMS` 校验. 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

1.3.7 起可以在设置里检查更新直接升级

- 主窗口, 设置页与写作页迁到 HX-UI-Qt modern UI (v0.26.0): 玻璃侧栏, 现代标题栏与设置页; 明暗跟系统, 也可在设置里选
- 换主题整页一次交叉淡入; 没有合成器模糊时侧栏用壁纸取样的玻璃或实色
- 输入法: Wayland 上先用合成器的 text-input, fcitx5 插件只作后备; AppImage 不再带 xcb

详见 [CHANGELOG](https://github.com/HengXin666/HXLoLi-Studio/blob/main/CHANGELOG.md)
