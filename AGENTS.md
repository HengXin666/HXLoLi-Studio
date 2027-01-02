# AGENTS.md

- 文本规则遵循 HX-Home `.agents/rules.md`: 中文正文用英文标点, 句末不加句号, 单文件 ≤500 行
- 提交格式 `[type(scope)]: 说明`, 正文写为什么; main 公开在 GitHub, 只经由 feat 分支合并; 发版改 CMakeLists 版本号后推 v<版本> 标签, release 工作流打 AppImage 发到 Release
- 提交前 `clang-format -i src/*/*.cpp src/*/*.h` 并 `cmake --build build` 无警告
- 每份状态一个所有者: 配置只有 `src/app/config` 写, 写作配置只有 `src/write/write_config` 写; 窗口不知道歌词来源; 输出匹配不碰窗口
- 空闲时不得有定时器或轮询, 只在内容变化时重绘
- GUI 验证要用用户会话环境 (`WAYLAND_DISPLAY`, `XDG_RUNTIME_DIR`, `DBUS_SESSION_BUS_ADDRESS`), 截图用 `spectacle -b -n -f -o <png>`; 用 `WAYLAND_DEBUG=client` 看 `set_input_region` 确认点击穿透
- `render/` 归渲染工作线, 其他工作线不要改
- 写作是主窗口的一页: 本机一侧 (`src/write/`) 编进主程序, 不依赖 QtWebEngine; 只有 `src/ui/WriteView.qml` import QtWebEngine, 由写作页的 Loader 在第一次打开时建, 其它 QML 与 C++ 不得引用 QtWebEngine
- 界面组件来自 HX-UI-Qt (`import HxUi as Hx`, CMake FetchContent 固定 tag (现为 v0.26.0); 本地联调 `-DFETCHCONTENT_SOURCE_DIR_HXUIQT=<检出>`): 颜色, 圆角, 动效与字体只取 `Hx.Theme` 令牌, 不写色值; 缺的组件先加进 HX-UI-Qt 发版再升 tag, 不在本仓库另做
- 界面用 HX-UI-Qt 的 modern UI: AppWindow, Sidebar, PageHost, Page / SettingsGroup / SettingRow, 明暗默认跟系统, 设置页的选择存在 config.json 的 themeMode; 本地没有主题垫片, 图标只用 `Hx.Icon` / `iconName` (Lucide), 颜色直接读 `Hx.Theme`; 菜单 `Hx.Menu`, 弹窗 `Hx.Dialog`, 输入框 `Hx.TextField`, 进度 `Hx.SeekBar` / `Hx.Slider`, 提示 `Hx.Tooltip`
- 写作网页里的界面色值暂同迁移前的本地主题 (已删), 之后改用 `@hx/ui` 的 CSS 令牌
- 不在本机启动博客的 dev server 做测试; 精确预览由用户自己点
