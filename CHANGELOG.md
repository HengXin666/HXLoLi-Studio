# 更新日志 / Changelog

格式参考 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/), 版本号遵循 [语义化版本](https://semver.org/lang/zh-CN/)

## [Unreleased]

## [1.6.1] - 2027-01-03

### 界面 (#83)

- HX-UI-Qt 升到 v0.30.0: 滚轮连续快滚会加速, 内容超出时滚动条常显 (静止时淡一些), 令牌同步 HX-UI 2.33.0 (默认配色不变)

## [1.6.0] - 2027-01-02

### 界面 (#79)

- 主窗口, 设置页与写作页迁到 HX-UI-Qt modern UI: 玻璃侧栏, 现代标题栏与设置页, 写作页换用 HxUi 组件, 删掉本地主题垫片; 明暗跟系统, 也可在设置里选并存进配置

### 变更 (#81)

- HX-UI-Qt 升到 v0.26.0: 换主题整页一次交叉淡入, 不再逐个控件渐变; 没有合成器模糊时侧栏用壁纸取样的玻璃或实色, 不会透明
- 输入法: Wayland 上先用合成器的 text-input, 自带的 fcitx5 插件只作后备 (`QT_IM_MODULES=wayland;...;fcitx`); 会话是 Wayland 时平台固定为 wayland, AppImage 不再带 xcb 平台插件

## [1.5.0] - 2027-01-01

### 功能 (#75)

- 单实例套接字新命令 `lyrics watch`: 连着不断, 每换一句推一行当前歌词 `{title, prev, line, next, translation}`, 灵动岛据此在岛上显示歌词; 歌词行由当前 ASS 按博客朴素歌词的规则还原, 只在下一句开始时醒, 暂停不醒

## [1.4.0] - 2026-12-31

### 功能 (#71)

- 桌面歌词可以遥控: 单实例套接字收 `lyrics on|off|toggle` 与 `lyrics?`, 回 `on` 或 `off`; 命令行 `--lyrics-on` `--lyrics-off` `--lyrics-toggle` `--lyrics-state`; 托盘的「显示桌面歌词」跟着变
- MPRIS Metadata 带 `hxloli:lyricsShown`, 灵动岛的播放卡据此显示「桌面歌词」开关

## [1.3.9] - 2026-12-28

### 界面

- 应用图标换成博客看板娘的 Q版: 戴耳机拿笔写博客, 画风同 HX 其它应用的新图标 (#66)

## [1.3.8] - 2026-12-20

### 界面

- 界面改用 HX-UI-Qt (v0.3.4) 的主题令牌: 背景更深 (#090a0c), 卡片与浮层不再带紫调, 品牌粉色保留; 状态与博客来源的金色换成 warning 橙黄, 本地来源与渲染耗时的蓝色换成 info 蓝; 窗口与卡片圆角 18 → 16; 动效稍快 (160/320 → 150/250 ms), 系统开了减弱动效时直接到终态
- 界面字体改由 HX-UI 字体栈选第一个已装的 (装了 Geist 就是 Geist), 并带全部 CJK, 符号与 emoji 回退; 托盘菜单与写作页的界面文字跟着变
- AppImage 带上 HX-UI-Qt 用到的 QtQuick.Effects 等 QML 模块

### 性能 (#62)

- 字形缓存启动时一次建成整张: OpenGL 下缓存每长一次 Qt 都整张重传 (约 37 ms), 新的中日文字一出现就卡一帧; 现在之后的新字形上传 0 到 3 ms, 本地歌接上列表那一帧不再卡. 代价是窗口第一次出来多约 2 秒. Vulkan 能更快但在 NVIDIA 上与编辑器 (WebEngine) 一起会设备丢失, 没用
- 性能脚本在自己起的无头 KWin 里开窗, 可截图

## [1.3.7] - 2026-12-20

### 性能 (#58)

- 本地歌照自己的索引 (`local-index.json`, 格式升到 2) 直接上屏, 不再先遍历目录; 后台再核对一遍, 只有新增或改过 (大小, 修改时间) 的文件才用 TagLib 解析, 有变化才换上新结果
- 盯着音乐文件夹, 里面有增删改名时防抖 1.5 秒后在后台核对, 不用手动刷新
- 往下滚到本地歌不再边滚边冒: 列表上下各预建两屏的行, 小封面按显示尺寸 (80px) 存且按内容去重, 缓存里有的封面直接显示不淡入, 缺图的音符图标按需异步建. 实测滚动时 >33 ms 的帧从 4 帧降到 0
- 性能记录列出每个超过 33 ms 的帧; `tools/perf-switch.sh --covers=K` 用 K 张不同封面量滚动

## [1.3.6] - 2026-12-20

### 性能 (#56)

- 启动时只上屏博客曲库; 本地歌在选本地音乐, 搜索, 全部歌曲滚到底, 上次播放的是本地歌或改了文件夹时才扫, 扫完接在博客曲库后面, 滚动位置不跳
- 本地扫描结果按 路径 + 大小 + 修改时间缓存在 `~/.cache/hxloli-studio/local-index.json`, 没变的文件不再读标签; 列表与侧栏用 96px 小封面 (`thumbs/`); 排序键与搜索文本每首只算一次
- 曲目列表复用行, 悬停播放键与正在播放标记按需建
- 音乐与写作切换: 内容区一次定好位置与大小, 侧栏与播放条只平移与淡入淡出, 不再逐帧重排曲目行或编辑器; 编辑器等换页动画放完才建. 实测第一次切换的 >33 ms 帧从 6 到 8 帧降到 0
- `HXDL_PERF_LOG` / `HXDL_PERF_SCRIPT` 性能记录与 `tools/perf-switch.sh`

## [1.3.5] - 2026-12-15

### 修复

- AppImage 带上 fcitx5 输入法插件: 之前 Release 包里只有 ibus 与 compose, fcitx5 用户在新建标题, 搜索等输入框里打不了中文 (#50)

## [1.3.4] - 2026-12-14

### 写作页图片对齐 VSCode (#46)

- 文件树鼠标停在图片上: 旁边出缩略图与 `宽 × 高 · 大小`, 颜色沿用 VSCode 主题的悬停框
- 编辑器里鼠标停在图片链接 (`![](...)`, `<img src>`) 上: 悬停框显示图片与尺寸, 同 VSCode 的 Markdown 悬停
- Ctrl+单击链接: 图片开图片标签, 文档开标签, 网址交给浏览器
- 在 `](` 与 `<img src="` 里补全路径: 文章同目录及输入的子目录, `../`; 图片排前面, 展开详情带预览 (同 VSCode 的 `markdown.suggest.paths` 与 Markdown All in One)
- 文件树改名后按 VSCode 的 `markdown.updateLinksOnFileMove.enabled` (`never` 默认 / `prompt` / `always`) 改其它文档里的相对链接, 保留 `./` 前缀, 尖括号与锚点

## [1.3.3] - 2026-12-14

### 写作页图片 (#42)

- 粘贴或拖进图片存成 `HX_YYYY-MM-DD_HH-mm-ss.<ext>`, 与文章同目录; 插入 `![ ##w700##](HX_...png)`, 光标停在描述处; `link` 模板支持 `{cursor}`, 配置里旧的默认链接读到时换新
- 文件树列出 png, jpg, gif, webp, svg 等图片, 图标走 VSCode 文件图标主题, Git 状态照样上色; 存图后文件树刷新
- 点图片打开图片标签: 适应窗口与原始大小切换 (以点击处为中心), Ctrl+滚轮缩放, 状态栏显示尺寸, 大小与比例; 标签随会话恢复

### 修复

- 粘贴与拖放图片没有反应: Monaco 在编辑器容器上先拦下 paste 并停止传播, 监听改挂到外层 (#42)

## [1.3.2] - 2026-12-14

### 修复

- 歌词缓存每个仓库相对路径存一份 `files/<rel>`, 不再按 CDN tag 整份重下; 启动时把旧的 `files/<tag>/` 与旧应用目录收拢过来, 上限 512 MB, 超出从最久没用的删起 (#38)
- 本地有就直接用, CDN tag 变了才带 `If-None-Match` 在后台核对, 内容真的变了才原子替换并换上新歌词; 核对失败保留旧文件 (#38)
- 本地没有时网络错误与 5xx 最多试 3 次再报错 (#38)

## [1.3.1] - 2026-12-14

### 写作页显示 Git 状态, 同 VSCode (#32)

- 文件树按 `git status --porcelain=v2` 给文件名上色并在右侧标字母: U 未跟踪, A 新增, M 修改, R 改名, D 删除, `!` 冲突; 含改动的文件夹带圆点, 被忽略的变暗; 标签名同样上色
- 编辑器行槽对比 HEAD: 新增绿条, 修改竖条, 删除小三角, 边打字边更新
- 颜色取 VSCode 主题的 `gitDecoration.*` 与 `editorGutter.*`, 没有时用 VSCode 默认值
- 保存, 文件树操作, 回到窗口, `.git` 或文件树目录变动时刷新, 空闲不轮询; 博客目录不是 Git 仓库时没有装饰

### 修复

- 写作页编辑框只会变宽不会变窄, 拖分隔条时盖住预览 (#33)

## [1.3.0] - 2026-12-13

### 写作页文件树, 主导航与 VSCode 主题 (#22)

- 文件树右键: 新建文件 (无扩展名补 `.md`, 建完直接打开), 新建文件夹, 原地重命名, 删除 (确认后进回收站); 打开的标签跟着改名或关闭
- 进写作页时主导航带动画收起, 标题栏左侧换成程序图标与 "返回音乐"; 离开写作页时恢复
- 编辑器配色与文件树的颜色, 图标按 VSCode 的 `workbench.colorTheme` 与 `workbench.iconTheme` 运行时读取, 回到窗口时重读; 没装 VSCode 或关了 "沿用 VSCode" 时用内置配色与图标

### 写作页布局 (#25)

- 文件树 | 编辑区 | 预览之间的分隔条都能拖, 宽度与播放器形态记在 `write.json` 的 `ui.layout`, 重启后保留; 文件树 160-520px, 编辑区至少 360px, 预览至少 240px
- 页头并进标题栏: 只留 "新建文章" 与 "发布", 其余 (新建日报, 文件树, 预览, 精确预览, VSCode, 专注, 写作设置) 收进 "更多" 菜单, 带开关状态与快捷键
- 写作页里播放条右边多一个按钮, 收成文件树下的迷你播放器 (进度, 封面, 上一首 / 播放 / 下一首), 迷你播放器可展开或隐藏; "更多" 菜单里也能切; 离开写作页恢复完整播放条

### 检查更新不再因 GitHub 限流报错 (#26)

- GitHub API 未登录每小时只给 60 次, 超了回 403, 以前显示成 "检查更新失败"; 现在遇到 403 或 429 改走网页的 releases/latest 跳转拿版本号, AppImage 与 `SHA256SUMS` 按固定文件名下载, 校验照旧
- 设置了 `GITHUB_TOKEN` 或 `GH_TOKEN` 时查 Release 带上 token (只发给 API); 网页也拿不到时提示 "GitHub 接口达到访问次数上限" 和怎么办

### 预览照博客真实渲染 (#24)

- 快速预览改用博客自己的 Docusaurus 流水线 (配置, mdx-loader, remark/rehype 插件) 渲染当前这一篇, DOM 照 theme-classic 与博客 swizzle 的组件, 样式用博客构建出的样式表; 和线上文章页并排截图, 正文区域像素差在 0.1% 以内
- 去掉 markdown-it, KaTeX, Prism 与手写的近似样式; 配置里的 `css` 不再使用

## [1.2.0] - 2026-12-13

### 写作并入主窗口 (#20)

写作不再是另一个窗口, 而是主窗口侧栏里的一页, 和曲库, 设置共用同一个无边框窗口, 标题栏与页面切换

- 托盘 "写作", 侧栏 "写作", `--write` `--new` `--open` 都交给已在运行的实例, 叫出主窗口并切到写作页; 不再有 `--write` 独立进程与 `libhxdl-write.so` 插件
- 只听歌不付写作的代价: 编辑器 (QtWebEngine) 在写作页第一次打开时才由 QML 加载, 之前不起 Chromium 进程, 主程序也不链接 QtWebEngine
- 文件树, 标签栏, 页头按钮, 外部改动提示, 状态栏, 新建与发布对话框, 通知都改成主窗口的 QML 组件; 网页里只剩 Monaco 与预览
- 写作设置搬进设置页的 "写作" 一节, 用与其它设置相同的卡片, 设置行, 开关与输入框; 选博客仓库用自绘的文件夹选择器 (同 "添加音乐文件夹"), 不再弹系统文件对话框; 原来设置框里的 JSON 编辑器换成 "打开 write.json" 与 "恢复默认"
- 专注模式收起侧栏, 标题栏, 播放条, 页头, 文件树与标签栏, 主窗口全屏; Esc 或 F11 退出; 发布中从托盘退出会先叫出写作页提示
- 写作页里空格, Ctrl+F, Ctrl+方向键归编辑器, 不再被播放器快捷键抢走

### 统一外观

- 界面字体: 整个程序用同一个界面字体 (Noto Sans CJK SC), 不再跟系统默认字体走 (KDE 默认字体设成等宽字体时, 主窗口里的文字曾经都是等宽字体); 网页里的界面文字 (查找框, 预览里的占位提示) 也用它
- 编辑器默认沿用 VSCode 的编辑器设置: 读 `~/.config/Code/User/settings.json` (JSONC) 里的字体, 字号, 行高, 连字, tab, 换行, 光标等与 `[markdown]` 覆盖, 没写的用默认值; 设置页可关, 路径可改
- Monaco 配色与主窗口一致: 背景, 选区, 行号, 补全与悬停浮层, 滚动条 (6px 圆角, 不滚动时淡出); 右键菜单用 WebEngineView 自带的菜单
- 预览正文与代码字体取博客 (Infima 与博客 `custom.css`) 的字体, 滚动条与主窗口一致
- 图标: 写作里的按钮, 文件树, 标签, 发布阶段, 提示条都是与原有图标同一套 (Material, 24 格) 的 SVG 路径, 加进 `Theme.icon`; 去掉文字字符图标 (☰ ◧ ⚙ ✎ ○ ✓ › ▾)
- 抽出共用组件: `PillButton` (胶囊按钮), `ToggleSwitch`, `SettingCard` / `SettingRow` / `SettingToggle`, `FieldBox` (输入框), `HxPopup` (对话框底), `Toast` (通知), `OptionMenu` (原排序菜单); 曲库页, 文件夹选择器, 更新, 关于也改用它们

## [1.1.0] - 2026-12-13

### 改名为 HXLoLi Studio

它已不只是桌面歌词, 也是 HXLoLi 博客的本地写作客户端, 所以改名; 仓库 HXLoLi-DeskLyrics → [HXLoLi-Studio](https://github.com/HengXin666/HXLoLi-Studio) (旧地址自动跳转), 项目主页 https://hengxin666.github.io/HXLoLi-Studio/

- 命令 `hx-desk-lyrics` → `hxloli-studio`, AppImage `HXLoLi_Studio-<版本>-x86_64.AppImage`, 显示名 HXLoLi Studio
- MPRIS 服务名 `org.mpris.MediaPlayer2.hxloli_studio`; 单实例套接字, layer-shell scope, 桌面文件与图标名都随之改为 `hxloli-studio`
- 与博客的桥接协议与端口 (WebSocket 47821) 不变, 博客的 "桌面歌词" 开关照常可用
- 迁移: 首次启动时, 若 `~/.config/hxloli-studio` 不存在, 把 `~/.config/hx-desk-lyrics` 整个复制过来 (浮窗位置与钉住的显示器, 播放器设置, `write.json`); 缓存 `~/.cache/hx-desk-lyrics` 同样复制 (同一文件系统上用硬链接, 不多占空间), 写作发布用的 worktree 除外; 旧目录原样保留, 确认无误后可自行删除
- 自启动: 开着 "登录后自启" 的, 首次启动时把 `~/.config/autostart/hx-desk-lyrics.desktop` 换成指向新程序的 `hxloli-studio.desktop`, 不会登录时起两份; 旧版本 (1.0.x) 仍在运行的话先退出它, 两者会争同一个桥接端口

### 写作

- 博客写作客户端 (#10): 托盘, 主窗口侧栏或 `--write` 打开的写作窗口, 在独立进程里按需加载 QtWebEngine, 播放器与桌面歌词不加载它
- 编辑: 离线打包的 Monaco (VSCode 键位), Markdown / MDX 高亮, 文件树, 标签页, 自动保存, 外部改动不覆盖
- 新建: "新建日报" 一键按今天的日期建文件并把光标放进正文, "新建文章" 只问类型与标题; 命令行 `--new daily` `--new article --title`
- 图片: 粘贴或拖入即存进配置的目录并插入链接
- 预览: 与编辑器同步滚动的快速预览 (前置元数据, KaTeX, 代码高亮, 提示块, 博客 CSS, MDX 组件占位); 一键精确预览, 在博客目录起 dev server 看真实页面
- 发布: 在独立 worktree 里建分支, 提交, 推送, 开 PR, 检查通过后 squash 合并, 等部署后给出线上地址; 支持试运行
- 专注模式: 全屏, 只留编辑区, 字数, 可选计时
- "在 VSCode 中打开": 打开博客工作区并跳到当前行, 命令与工作区可配置
- Snippets (#17): VSCode 格式 (带注释与多余逗号的 JSON, prefix / body 数组, scope, description), tab stop, 占位符, choice, 变量与变换; Monaco 独立版不认的变量 (文件名, 目录, 剪贴板, CURRENT_*, UUID, RANDOM 等) 先算好再插入; 输入前缀弹出补全, Tab / Enter 展开; 来源依次为 profile 自己的 snippets 文件, 可选的 VSCode 用户目录 (`~/.config/Code/User/snippets`, 可配置), HXLoLi 自带的 `mdBlogBegin` 与 `mdTime`
- 配置: `~/.config/hxloli-studio/write.json`, 可有多个博客 profile, 内容类型, 模板, 预览, 发布与外部编辑器全都可改; 自带 HXLoLi profile

### 自更新

- AppImage 自更新 (#16): 启动时查 GitHub 最新 Release (一天最多一次), 设置页 "更新" 与托盘有 "检查更新"; 可关自动检查, 可选只提示或自动下载并安装
- 按 `SHA256SUMS` 校验, 不符拒绝; 写同目录临时文件后原子 rename, 旧文件留一份在 `.old/`; 文件名带旧版本号时换成新版本号, 自启动项改指新路径; "立即重启" 等旧进程退出 (放开单实例与端口 47821) 后启动新文件
- 只在以 AppImage 运行且所在目录可写时启用, 源码构建提示用 git 更新; 设置存在 `~/.config/hxloli-studio/update.json`

### 播放器

- 媒体键: 实现 MPRIS2 (`org.mpris.MediaPlayer2.hxloli_studio`), 笔记本的播放/暂停, 停止, 上一首, 下一首键可以控制播放器, 也会出现在 Plasma 的媒体小部件与锁屏上 (#11)

### 构建

- 新依赖 qt6-webengine, qt6-webchannel, 构建时 npm (`-DHXDL_WRITER=OFF` 可不要); AppImage 带上 QtWebEngine 运行文件, 体积变大约 100 MB

## [1.0.1] - 2026-12-13

### 修复

- 解锁后拖动或隐藏过浮窗, 再锁定时解锁按钮一直显示不消失 (#8)

### 文档

- README 重写: 讲清 KDE Wayland 上拖拽, 点击穿透, 透明置顶与记忆显示器的实现, 附动态图解
- 项目主页 (GitHub Pages), 贡献指南, 行为准则, 安全策略, Issue 与 PR 模板
- CI: 推送与 PR 时编译, Pages 自动部署

## [1.0.0] - 2026-12-12

第一个公开版本: 独立的桌面歌词播放器, 歌词与 HXLoLi 博客逐像素一致

### 桌面歌词

- 原生编译博客用的 fork libass 与依赖, 支持 VSFilterMod 扩展标签, 13 个测试时刻与博客 wasm 逐字节一致
- layer-shell 透明置顶浮窗, 锁定后点击穿透, 可选 Overlay 层盖住全屏窗口
- 按 EDID 摘要与连接器名识别显示器, 重启后回到原来那块屏原来的位置, 与鼠标在哪无关
- 每块屏一层透明 surface, 歌词框用全局坐标, 多屏实时拖动全程跟手, 缩放不同的屏也不跳
- 拖边缩放, 可锁定歌词区比例; 解锁时标出歌词实际范围, 双击裁到歌词大小
- 歌词随框放大且清晰, 省电 / 均衡 / 清晰三档; 加载中提示, 换歌立即清空
- 博客网页通过本机 WebSocket 推送曲目与进度

### 播放器

- 博客曲库与本地音乐: TagLib 标签与内嵌封面, 同名 ASS 当歌词, 按文件夹, 专辑, 歌手分组与排序
- 无边框暗色主窗口, 自绘文件夹选择器, 横跨窗口的进度条, 长歌名滚动
- 设置与性能页: CPU, 内存, 每帧渲染耗时, 本地缓存统计与清理
- 托盘, 登录后自启, 单实例, 命令行遥控 (`--toggle` `--next` `--prev` `--play` `--seek`)

### 构建与发布

- 推 `v*` 标签时在 Arch 容器里打 AppImage 并发布到 Release, 附 `SHA256SUMS`

[Unreleased]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.4.0...HEAD
[1.4.0]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.3.9...v1.4.0
[1.3.9]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.3.8...v1.3.9
[1.3.8]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.3.7...v1.3.8
[1.3.7]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.3.6...v1.3.7
[1.3.6]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.3.5...v1.3.6
[1.3.5]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.3.4...v1.3.5
[1.3.4]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.3.3...v1.3.4
[1.3.3]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.3.2...v1.3.3
[1.3.2]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.3.1...v1.3.2
[1.3.1]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.3.0...v1.3.1
[1.3.0]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.2.0...v1.3.0
[1.2.0]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.1.0...v1.2.0
[1.1.0]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.0.1...v1.1.0
[1.0.1]: https://github.com/HengXin666/HXLoLi-Studio/compare/v1.0.0...v1.0.1
[1.0.0]: https://github.com/HengXin666/HXLoLi-Studio/releases/tag/v1.0.0
