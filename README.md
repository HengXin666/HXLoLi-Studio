<p align="center">
  <img src="docs/images/banner.svg" alt="HXLoLi Studio: 博客写作 + 播放器 + KDE Wayland 桌面歌词" width="100%">
</p>

<p align="center">
  <a href="https://github.com/HengXin666/HXLoLi-Studio/releases/latest"><img alt="release" src="https://img.shields.io/github/v/release/HengXin666/HXLoLi-Studio?style=flat-square&color=ff88ff&label=release"></a>
  <a href="https://github.com/HengXin666/HXLoLi-Studio/actions/workflows/build.yml"><img alt="build" src="https://img.shields.io/github/actions/workflow/status/HengXin666/HXLoLi-Studio/build.yml?branch=main&style=flat-square&label=build"></a>
  <a href="https://github.com/HengXin666/HXLoLi-Studio/actions/workflows/pages.yml"><img alt="pages" src="https://img.shields.io/github/actions/workflow/status/HengXin666/HXLoLi-Studio/pages.yml?branch=main&style=flat-square&label=pages&color=58c4ff"></a>
  <a href="./LICENSE"><img alt="license" src="https://img.shields.io/badge/license-Apache--2.0-bc8cff?style=flat-square"></a>
  <img alt="KDE Plasma 6 Wayland" src="https://img.shields.io/badge/KDE%20Plasma-6%20Wayland-1d99f3?style=flat-square&logo=kde&logoColor=white">
  <img alt="C++20 / Qt 6" src="https://img.shields.io/badge/C%2B%2B20-Qt%206.10%2B-41cd52?style=flat-square&logo=qt&logoColor=white">
</p>

<p align="center">
  <b><a href="https://github.com/HengXin666/HXLoLi">HXLoLi 博客</a>的本地客户端: 写日报与文章并一键发布, 播放博客曲库, 桌面歌词和博客上的 ASS 特效字幕逐像素一致</b><br>
  透明 · 置顶 · 锁定后点击穿透 · 多屏实时拖动 · 重启后回到原来那块显示器<br>
  <sub>Formerly HXLoLi-DeskLyrics (HXLoLi Music). A blog writing client, music player and desktop lyrics for KDE Plasma 6 Wayland: borderless, transparent, always on top, click-through, and it remembers which monitor it belongs to</sub>
</p>

<p align="center">
  <a href="https://github.com/HengXin666/HXLoLi-Studio/releases/latest"><b>⬇ 下载 AppImage</b></a> ·
  <a href="https://hengxin666.github.io/HXLoLi-Studio/">项目主页</a> ·
  <a href="#它是怎么做到的-kde-wayland-上的四个问题">实现原理</a> ·
  <a href="docs/how-it-works.md">技术详解</a> ·
  <a href="https://github.com/HengXin666/HXLoLi-Studio/issues">反馈</a>
</p>

---

## 这是什么

> 原名 HXLoLi-DeskLyrics (程序名 HXLoLi Music, 命令 `hx-desk-lyrics`), 1.1.0 起改名 HXLoLi Studio, 命令 `hxloli-studio`; 旧仓库地址会自动跳转, 旧配置与缓存在首次启动时复制过来, 见 [CHANGELOG](CHANGELOG.md)

我 (Heng_Xin) 的博客 HXLoLi 有一个全局音乐播放器, 歌词是 ASS 特效字幕, 用自己 fork 的 [SubtitlesOctopus](https://github.com/HengXin666/JavascriptSubtitlesOctopus) 在浏览器里渲染; 我一直想要它的 **桌面版**: 不开浏览器也能听, 歌词浮在所有窗口上面, 钉在我选的那块显示器上, 并且和网页上看到的一模一样

在 KDE Wayland 上, 这几件 X11 时代顺手就能做的事都变难了: 普通窗口不能指定自己的位置, 不能要求置顶, 新窗口总是出现在鼠标所在的屏, 多屏缩放不同时坐标还会乱; HXLoLi Studio 把它们逐个解决了, 下面 [它是怎么做到的](#它是怎么做到的-kde-wayland-上的四个问题) 一节讲清每一步

<p align="center"><img src="docs/images/overlay.webp" alt="桌面歌词浮在其它窗口之上" width="72%"></p>
<p align="center"><sub>桌面歌词: 浮在其它窗口之上, 锁定后鼠标直接点到下面的窗口</sub></p>

<p align="center"><img src="docs/images/player.webp" alt="播放器主窗口" width="88%"></p>
<p align="center"><sub>主窗口: 博客曲库与本地歌曲, 设置与性能页 (打开时才采样)</sub></p>

## 它是怎么做到的: KDE Wayland 上的四个问题

先说为什么难; X11 上, 窗口自己说 "我要在最上面, 放在 (x, y), 不要边框, 鼠标穿过我", 窗口管理器照办; Wayland 把这些权力都交给了合成器:

| 想做的事 | 普通窗口 (`xdg_toplevel`) 在 Wayland 上 | 这里的做法 |
| --- | --- | --- |
| 放在指定的屏, 指定的位置 | 不能指定位置, 新窗口跟着鼠标走 | layer surface 自己选屏, 铺满整屏, 歌词框画在里面 |
| 置顶 | 不能要求置顶 | 放进 layer-shell 的 `Top` 或 `Overlay` 层 |
| 记住位置 | KWin 窗口规则只能写全局绝对坐标, 屏幕排布或缩放一变就错 | 存 "哪块显示器 (EDID) + 屏内坐标" |
| 鼠标穿透 | 没有 "置顶 + 穿透" 的窗口类型 | 设置 surface 的输入区域 (input region) |

能让客户端自己决定 "哪块屏, 哪一层" 的只有 [wlr-layer-shell](https://wayland.app/protocols/wlr-layer-shell-unstable-v1) 协议 (桌面面板, 通知, 锁屏都用它), KDE 的实现是 [layer-shell-qt](https://invent.kde.org/plasma/layer-shell-qt); 整个浮窗就建在它上面

### 1. 拖拽: 每块屏一张透明画布, 歌词框只是上面的一个矩形

<p align="center"><img src="docs/images/drag.svg" alt="拖拽示意: 两块屏各一张透明 surface, 歌词框跨屏拖动" width="100%"></p>

最直观的做法是 "surface 和歌词框一样大, 拖动时改 layer-shell 的 margins"; 实测这样拖会抖: 每改一次 margins 都要等合成器一次 configure 往返, 鼠标已经走远了框才挪过去; 而且 layer surface 一旦创建就 **不能换输出**, 跨屏只能销毁重建, 拖到屏幕边界时会闪

现在的做法 (`src/window/overlay_hub.cpp`, `src/window/overlay_window.cpp`, `src/app/controller.cpp`):

1. **每块屏一张铺满的透明 layer surface** (四边锚定, 边距 0), 歌词框是画在上面的一个矩形, 位置用 **整个桌面的全局逻辑坐标** 记 (`OverlayHub::box_`)
2. **按下**: 记下指针的全局坐标 (本屏原点 + 窗口内坐标), 并把 **所有屏** 的 surface 都映射出来; 按住期间 Wayland 把指针隐式交给按下的那个 surface, 鼠标出了本屏也照样收到移动事件
3. **拖动**: 只改这个矩形; 每块屏重画 "旧框 ∪ 新框" 落在自己身上的那一小块, 输入区域跟着框走; 没有任何协议往返, 所以跟手; 框伸到哪块屏, 那块屏就画出框的那一部分, 可以跨在两块屏中间
4. **松手**: 框中心所在 (或离它最近) 的屏成为 **主屏**, 框被夹回这块屏内, 写入这块屏的身份与屏内坐标, 不再被框压着的 surface 收起; 整个过程 **不重建** 主屏的 surface
5. **缩放不同的屏** (作者的两块是 1.5 与 1.7): 歌词帧按主屏的缩放出图, 画到别的屏时由 QPainter 换算; 主屏一换, 按新缩放重新出图, 所以不跳也不糊

此外: 边缘 13 px 内是拖边缩放, 右键菜单可 "缩放时锁定比例"; 解锁时粉色虚线标出歌词实际占的范围, 双击空白处把框裁到这么大

### 2. 穿透: 看得见的像素不一定收鼠标

<p align="center"><img src="docs/images/click.svg" alt="穿透示意: 解锁时输入区是歌词框, 锁定时只剩锁按钮" width="100%"></p>

Wayland 的每个 surface 都有一个 **输入区域**, 只有落在区域里的点击才交给这个 surface, 其余的合成器直接交给下面的窗口; 画面上的像素和输入区域是两回事 (`OverlayWindow::applyInputRegion`):

| 状态 | 输入区域 | 效果 |
| --- | --- | --- |
| 解锁 | 歌词框与本屏的交集 | 框内可拖动, 拖边缩放, 点控制条, 右键菜单; 框外整屏穿透 |
| 锁定, 主屏 | 只有锁按钮那 30×30 (24 px 图标外扩 3 px) | 歌词本身也穿透, 鼠标照常点到下面的窗口 |
| 锁定, 其它屏 | 空 | 整张 surface 完全穿透 |

- 区域为空时给窗口设 `Qt::WindowTransparentForInput`, 否则 `QWindow::setMask()`; QtWayland 把它们变成 `wl_surface.set_input_region`
- 锁按钮平时不画, 鼠标进到那一小块才出现, 刚锁上和鼠标离开后再留 1.5 s, 交互照搬 [HX-Music](https://github.com/HengXin666/HX-Music) 的 LyricsWindow
- 想亲眼看: 先退出已在运行的实例, 再 `WAYLAND_DEBUG=client hxloli-studio 2>&1 | grep set_input_region`, 点锁定时能看到区域变化

### 3. 整体无边框, 透明, 置顶: 不是窗口, 是 layer-shell 的一层

<p align="center"><img src="docs/images/layers.svg" alt="layer-shell 分层示意: 歌词 surface 在 Top 或 Overlay 层" width="100%"></p>

每块屏上的 surface 由 `LayerShellQt::Window` 配置 (`OverlayWindow::map`):

| 设置 | 值 | 作用 |
| --- | --- | --- |
| `setScreen` | 具体的 `QScreen` | 由程序决定在哪块屏, 与鼠标在哪无关 |
| `setLayer` | `LayerTop` (默认) 或 `LayerOverlay` | Top 在普通窗口之上; Overlay 连全屏视频与游戏也盖住 (设置页 "盖住全屏窗口", 或 `--layer overlay`) |
| `setAnchors` | 上下左右, 边距 0 | 铺满整块屏, 不由窗口管理器摆放 |
| `setExclusiveZone` | `-1` | 不把面板挤开, 也不被面板挤动 |
| `setKeyboardInteractivity` | `None` | 不抢键盘焦点, 打字不受影响 |
| `setActivateOnShow` | `false` | 出现时不打断当前窗口 |
| `setCloseOnDismissed` | `false` | 显示器拔掉时不退出, 由程序自己决定去留 |
| `setScope` | `hxloli-studio` | 让合成器与脚本认得出它 |

- **无边框**: layer surface 不是 `xdg_toplevel`, 合成器不给它加标题栏和边框; Qt 一侧再加 `FramelessWindowHint` 与 `WindowDoesNotAcceptFocus`
- **透明**: 窗口格式要 8 位 alpha (ARGB 缓冲), 每次重画先用 `CompositionMode_Source` 把脏区清成全透明, 再画框与歌词; 没画的像素 alpha 为 0, 合成器直接透出下面
- **省**: 只重画歌词框那一块, Wayland 只报这块的 damage; 不在用的屏的 surface 取消映射

### 4. 记忆显示器: 认的是显示器本身, 不是接口名

<p align="center"><img src="docs/images/edid.svg" alt="记忆显示器示意: 换接口后按 EDID 认回原来的屏" width="100%"></p>

只记连接器名 (`HDMI-A-3`) 不够: 换个接口名字就变, 插拔顺序也会影响编号; 程序给每块屏算一个 `OutputIdentity` (`src/output/output_identity.cpp`):

- 连接器名, 厂商, 型号 (去掉 KWin 加在前面的 `<连接器>-`), 序列号
- **EDID 摘要**: 读 `/sys/class/drm/card*-<连接器>/edid` (普通用户可读), 取 base block 第 8 到 17 字节 (厂商 ID, 产品码, 32 位序列号, 生产周与年) 的 sha256 前 16 位

启动时, 以及每次 `screenAdded` / `screenRemoved`, 控制器给当前每块屏打分, 取最高分, 不到 60 不认:

| 情况 | 分数 |
| --- | :-: |
| EDID 相同, 连接器相同 | 100 |
| EDID 相同, 换了接口 (`HDMI-A-3` → `HDMI-A-1`) | 90 |
| 读不到 EDID, 厂商型号相同且全场唯一, 连接器相同 | 80 |
| 读不到 EDID, 连接器与型号都相同 (同型号不止一块) | 75 |
| 厂商型号相同且全场唯一 (例如换了一台同款显示器) | 70 |
| 只有连接器名相同 | 40, 不认 |

- 位置存的是 **那块屏内的逻辑坐标** (相对左上角) 加框的宽高, 所以别的屏怎么排, 主屏缩放怎么变都不影响; 分辨率变小时框会被夹回屏内
- 那块屏不在: 浮窗 **收起**, 不跳到别的屏, 也不改写配置; 插回来时 `screenAdded` 触发重新匹配, 自动回到原位
- 配置在 `~/.config/hxloli-studio/config.json`, 用 `QSaveFile` 写临时文件再替换, 不会写坏
- `hxloli-studio --list-outputs` 列出每块屏的连接器, 厂商型号, EDID 摘要与几何

更深的细节 (渲染一致性, CPU 策略, 设计取舍) 见 [docs/how-it-works.md](docs/how-it-works.md) 与 [docs/design.md](docs/design.md)

## 功能

**桌面歌词**

- 与博客 **逐像素一致** 的 ASS 渲染: 原生编译 fork 的 libass 与全部依赖, 支持 `\1img` 贴图, `\fsvp`, `\moves3`/`\moves4` 等 VSFilterMod 扩展; 13 个测试时刻与博客 wasm 输出逐字节相同 ([render/RESULTS.md](render/RESULTS.md))
- 透明置顶, 可选盖住全屏视频与游戏; 锁定后点击穿透, 只有锁按钮能点
- 按 EDID 记住显示器: 换接口, 重启, 鼠标在哪都回到原来那块屏原来的位置; 那块屏没插就先收起, 插回来自动出现
- 多屏实时拖动, 框可以跨在两块屏中间, 缩放不同的屏也不跳
- 歌词随框变大且清晰 (画布按需放大), 省电 / 均衡 / 清晰三档; 解锁时标出歌词实际范围, 双击裁掉多余空白, 可锁定比例缩放
- 控制条照 HX-Music 的浮窗: 上一首, 播放, 下一首, 重播, 偏移 ±0.5 s, 锁定, 居中, 铺满, 关闭
- 歌词加载中有提示, 换歌立即清空上一首

**播放器**

- 博客曲库 ([HXLoLi-Music](https://github.com/HengXin666/HXLoLi-Music)): 音频, 多版本歌词, 字体按需下载并缓存
- 本地音乐: 自绘文件夹选择器, TagLib 读标签与内嵌封面, 同名 `.ass` 自动当歌词; 按文件夹, 专辑, 歌手分组, 五种排序
- 无边框暗色主窗口 (博客的暗色配色), 长歌名滚动, 横跨窗口的进度条
- 设置与性能页: 实时与近 30 秒的 CPU, 内存, 每帧渲染耗时; 本地缓存大小与分类清理
- 托盘, 登录后自启, 单实例, 命令行遥控, 可绑到全局快捷键
- 媒体键 (MPRIS2): 键盘上的播放/暂停, 上一首, 下一首直接可用, 也出现在 Plasma 的媒体小部件与锁屏上
- 也能接博客网页: 在博客播放器里打开 "桌面歌词", 网页把曲目与进度推给本机浮窗 (`ws://127.0.0.1:47821`)

## 博客写作客户端

主窗口侧栏里的 **写作** 页: 写一篇日报或文章, 旁边实时预览, 一键发布到博客, 不用开 VSCode; 和曲库, 设置同在一个窗口里, 从侧栏 "写作", 托盘菜单 "写作", 或命令行打开:

```bash
hxloli-studio --write                  # 叫出主窗口并切到写作页 (没在运行就启动)
hxloli-studio --new daily              # 新建 (或打开) 今天的日报, 光标落在正文
hxloli-studio --new article --title 标题
hxloli-studio --open blog/2026/12/13/01_日报.md
```

<p align="center"><img src="docs/images/writer.webp" alt="写作页: 左侧文件树, 中间编辑器, 右侧预览" width="88%"></p>

编辑器 (QtWebEngine) 在写作页第一次打开时才加载, 只听歌时不起 Chromium 进程

**写**

- Monaco 编辑器 (离线打包, VSCode 的键位), Markdown / MDX 高亮, 左侧内容目录的文件树, 多标签页
- 默认沿用 VSCode 的编辑器设置: 读 `~/.config/Code/User/settings.json` (路径可改, 带注释也行) 里的 `editor.fontFamily` `fontSize` `lineHeight` `fontLigatures` `tabSize` `wordWrap` `cursorStyle` `cursorBlinking` 等, 以及 `[markdown]` 里的覆盖; 没写的项用设置页里的默认值; 设置页 "写作" 里可关
- 停笔约 0.8 秒自动保存到文件本身; 文件在外部 (VSCode, git) 被改过时不覆盖, 由你选载入还是覆盖
- 粘贴或拖进图片: 按配置存进图片目录 (默认与文档同目录, `HX_<日期>_<时间>.png`, 同 VSCode 里的 `mdTime`), 在光标处插入 `![ ##w700##](HX_...png)`, 光标停在描述处; 快速预览照博客显示
- 文件树也列出图片 (png, jpg, gif, webp, svg 等), 图标与 Git 状态同文档; 点开是图片标签: 默认适应窗口, 单击在适应与原始大小间切换, Ctrl+滚轮缩放, 状态栏显示尺寸与文件大小; 鼠标停在图片上, 旁边出缩略图与尺寸
- 图片链接同 VSCode: 鼠标停在 `![](...)` 或 `<img src>` 上看图与 `宽 × 高 · 大小`; Ctrl+单击链接打开 (图片开图片标签, 文档开标签, 网址交给浏览器); 在 `](` 里输入时补全文章同目录 (及输入的子目录, `../`) 的图片, 文档与文件夹, 图片项带预览
- 文件树里改名后, 按 VSCode 设置 `markdown.updateLinksOnFileMove.enabled` 改其它文档里指向它的相对链接: `never` (VSCode 默认) 不改, `prompt` 先问, `always` 直接改; 关掉 "沿用 VSCode" 时不改
- 布局: 文件树与预览的宽度拖分隔条调整, 重启后保留; 标题栏只留 "新建文章" "发布", 新建日报, 视图开关, 精确预览, VSCode, 专注与写作设置收在 "更多" 菜单里; 播放条可收成文件树下的迷你播放器或隐藏, 回到曲库时恢复
- 专注模式 (F11): 全屏, 收起侧栏, 播放条与文件树, 只留编辑区, 预览可随时切换, 底部字数, 可选计时; Esc 或 F11 退出
- "在 VSCode 中打开" (Ctrl+Alt+O): 打开博客的工作区并跳到当前文件与光标所在行; 找不到 `code` 时给出提示
- Snippets (VSCode 格式): 输入前缀弹出补全, Tab 或 Enter 展开, Tab 在占位符间跳; 自带 HXLoLi 的 `mdBlogBegin` (前置元数据, 标题取文件名) 与 `mdTime` (`HX_年-月-日_时-分-秒`); 见下面配置里的 `snippets`

**预览**

- 快速预览 (默认): 同一窗口内只渲染当前这一篇, 和博客上的文章页一样; 与编辑器同步滚动, 编辑后约 0.1 到 0.3 秒重渲
  - 走博客自己的流水线: 后台一个 node 进程 (`src/write/node/`) 读博客仓库的 `docusaurus.config.ts`, 用博客 `node_modules` 里 Docusaurus 的 mdx-loader 与博客配置的 remark/rehype 插件 (GitHub 提示块, 公式, 引用关系) 编译, 再按 theme-classic 与博客 swizzle 的组件出同样的 DOM: 文章头 (标题, 日期, 阅读时间, 作者), 带锚点的标题, oneDark 代码块 (行号, 语言名, 复制, 同组代码块合成选项卡), 提示块, details, `##w800##` 图片, draw.io 图, 链接, 标签与 "编辑此页"
  - 样式就是博客线上那份构建出的样式表 (Infima, 主题 CSS 模块, `custom.css`, KaTeX), 下载后缓存在 `~/.cache/hxloli-studio/blog-style/`, 离线时用缓存或仓库里的 `build/`; CSS 模块的类名按 Docusaurus 的规则 (相对路径 + 类名的 xxhash64) 现算, 博客升级主题也对得上
  - 需要本机有 node, 博客仓库装过依赖 (`npm ci`); 只在浏览器里才出现的部分 (VSCode 风格代码块里的 Monaco, mermaid 图, PPT 嵌入) 用静态版本或占位框
  - `tools/preview-parity.py` 把几篇文章的预览和线上页面并排截图并算像素差
- 精确预览: 一键在博客目录跑配置的命令 (默认 `nice -n 19 ionice -c3 npm run start`), 等地址能访问后在右侧打开当前文档的真实页面, 回到快速预览时停掉它; 地址已经能访问 (你自己开着 dev server) 就直接用, 不另起

**发布**

点 "发布" (Ctrl+Alt+P), 在一个独立的 git worktree (`~/.cache/hxloli-studio/write-worktrees/`) 里完成, 不碰你的主检出和它没提交的改动, 也从不推到 main:

1. 拉取 `origin/main`, 建 worktree 与分支 (默认 `post/<日期>-<时间>`)
2. 复制当前文档和它引用的本地图片; 和 main 相比没有改动就停下
3. 跑发布前检查 (可选)
4. 提交, 推送, 用模板生成的标题与正文开 PR
5. 合并方式可选: 检查全部通过后 squash 合并 (默认), 立即合并, 或只开 PR
6. 等部署工作流跑完, 给出线上地址; 最后删掉 worktree 和本地分支

勾选 "试运行" 时只做到提交, 推送用 `git push --dry-run`, 只打印将要开的 PR; 需要 `git` 与已登录的 `gh`

**配置**

设置页的 "写作" 一节 (写作页右上角的设置按钮直接跳过去): 博客仓库 (用与 "添加音乐文件夹" 同一个文件夹选择器), 沿用 VSCode 编辑器设置与设置文件路径, 默认字号与换行, 专注计时, snippets; 其余配置在 `~/.config/hxloli-studio/write.json`, 设置页里 "打开 write.json" 用系统的默认程序打开它, 改完回到本窗口即生效; 一个配置里可以有多个 profile (多个博客), `active` 指定当前用哪个:

| 字段 | 作用 |
| --- | --- |
| `repo` | 博客仓库的本地路径, 由你选择 |
| `timezone` | 新建时取日期用的时区 (默认 `Asia/Singapore`) |
| `tree` | 文件树显示的目录 |
| `kinds[]` | 内容类型: `label`, 是否问标题 (`askTitle`), 每天只建一篇 (`once`), 目录 `dir` 与文件名 `file` 模板, 前置元数据与正文模板 `template` (`{cursor}` 是光标位置), 图片目录 `assetDir`, 图片文件名 `assetName`, 插入的链接 `link` (`{path}` 相对文档, `{name}` 文件名, `{cursor}` 插入后的光标位置), 上线路径 `route` |
| `publish` | `remote`, `base`, 分支名 `branch`, 提交与 PR 标题 `commitTitle` / `prTitle`, PR 正文 `prBody`, 发布前检查 `check` 与要软链进 worktree 的目录 `checkLinks`, 合并方式 `merge` (`auto` / `now` / `manual`) 与 `mergeMethod`, 线上地址 `liveUrl`, 部署工作流 `deployWorkflow` |
| `exactPreview` | 精确预览的命令 `command`, 端口 `port`, 页面地址 `url` |
| `snippets` | `builtin` 用不用自带的 HXLoLi snippets, `file` 本 profile 的 snippets 文件 (空为 `~/.config/hxloli-studio/snippets/<id>.code-snippets`), `vscode` 也读 VSCode 用户 snippets, 目录 `vscodeDir` (默认 `~/.config/Code/User/snippets`, 读 `markdown.json`, `mdx.json` 与 scope 含 markdown 或为空的 `*.code-snippets`); 同一前缀以 profile 文件, VSCode, 自带的顺序为准 |
| `editor` | 外部编辑器命令 `command` (默认 `code`), 参数模板 `args`, 工作区 `workspace` (空时用仓库里的 `.code-workspace`, 没有就用仓库目录) |

Snippets 的写法与 VSCode 相同 (带注释的 JSON, `prefix` / `body` 可为数组, `scope`, `description`; tab stop, 占位符, choice, 变量与变换); 变量在插入前由本程序算好: `TM_FILENAME` `TM_FILENAME_BASE` `TM_DIRECTORY` `TM_FILEPATH` `RELATIVE_FILEPATH` `TM_SELECTED_TEXT` `TM_CURRENT_LINE` `TM_CURRENT_WORD` `TM_LINE_INDEX` `TM_LINE_NUMBER` `WORKSPACE_NAME` `WORKSPACE_FOLDER` `CLIPBOARD` `CURRENT_*` (含 `CURRENT_SECONDS_UNIX`, `CURRENT_TIMEZONE_OFFSET`) `RANDOM` `RANDOM_HEX` `UUID` `BLOCK_COMMENT_START` `BLOCK_COMMENT_END` `LINE_COMMENT`; 时间用本机时区. 设置里可关 "输入前缀时提示 snippets" (`ui.snippetSuggest`), 关了仍可在前缀后按 Tab 展开

模板里可用的记号: `{YYYY}` `{MM}` `{DD}` `{HH}` `{mm}` `{ss}` `{date}` `{time}` `{title}` `{slug}` (标题转成的文件名) `{seq}` (目录里下一个两位序号) `{kind}`; 发布模板另有 `{action}` (新增 / 更新), `{branch}`, `{file}`, `{route}`; 外部编辑器参数有 `{workspace}` `{repo}` `{file}` `{line}` `{column}`

自带的 HXLoLi profile 照 [HXLoLi](https://github.com/HengXin666/HXLoLi) 现有的写法: 日报与文章都是 `blog/<年>/<月>/<日>/<序号>_<名字>.md`, 前置元数据 `authors` `title` `date` `tags`, 摘要后接 `<!-- truncate -->`, 图片与文档同目录; 提交与 PR 标题 `[docs(blog)]: 新增 日报 2026-12-13`, PR 正文以 `## Why` 开头; 线上地址 `https://km.woa.qzz.io/blog/...`

## 系统支持

| 环境 | 播放器 | 桌面歌词浮窗 |
| :-: | :-: | :-: |
| KDE Plasma 6 (Wayland) | ✅ | ✅ 主要测试环境 |
| Sway, Hyprland, niri 等支持 layer-shell 的合成器 | ✅ | 协议上可用, 未测试 |
| GNOME (Wayland) | ✅ | ❌ Mutter 没有 layer-shell |
| X11 会话 | ✅ | ❌ |

AppImage 在最新的 Arch Linux 上打包, 需要 glibc ≥ 2.44 (Arch, CachyOS, EndeavourOS 等直接可用); 其它发行版先看 `ldd --version`, 不够新请从源码编译

## 安装

**AppImage** (推荐): 从 [Releases](https://github.com/HengXin666/HXLoLi-Studio/releases/latest) 下载 `HXLoLi_Studio-<版本>-x86_64.AppImage`, 可用同页的 `SHA256SUMS` 校验

```bash
chmod +x HXLoLi_Studio-*-x86_64.AppImage
./HXLoLi_Studio-*-x86_64.AppImage
```

第一次打开后, 把歌词框拖到想要的屏和位置, 点锁定即可, 之后每次启动都回到那里; 托盘菜单或设置页里可以开 "登录后自动启动"

**更新**: AppImage 会自己更新 (1.1.0 起). 启动时查 GitHub 最新 Release (一天最多一次, 设置页可关), 默认只提示, 也可选 "自动下载并安装"; 设置页与托盘都有 "检查更新". 下载的 AppImage 按 `SHA256SUMS` 校验, 不符就丢弃; 通过后原子替换, 文件名带版本号的换成新版本号, 旧文件留一份在同目录的 `.old/`, 自启动项跟着指向新文件; 装好后点 "立即重启" 或下次启动生效. GitHub API 限流时改从网页地址取版本与文件; 设置环境变量 `GITHUB_TOKEN` 或 `GH_TOKEN` 可走带 token 的 API. 源码构建请用 git 更新

## 从源码编译

依赖: Qt 6.10+ (Base, Declarative, Wayland, WebSockets, Multimedia, Svg, WebEngine, WebChannel), layer-shell-qt 6, KF6 StatusNotifierItem, TagLib 2, CMake 3.25+, GCC 13+ 或 Clang 17+ (C++20), 写作编辑器另需 Node.js 与 npm (构建时按 `src/write/web/package-lock.json` 取网页依赖); 以 Arch 为例:

```bash
sudo pacman -S --needed base-devel cmake ninja git gperf \
    qt6-base qt6-declarative qt6-wayland qt6-websockets qt6-multimedia qt6-multimedia-ffmpeg qt6-svg \
    qt6-webengine qt6-webchannel nodejs npm \
    layer-shell-qt kstatusnotifieritem extra-cmake-modules taglib

git clone https://github.com/HengXin666/HXLoLi-Studio && cd HXLoLi-Studio
git clone https://github.com/HengXin666/JavascriptSubtitlesOctopus ../octopus-fork
render/deps/build-fork-deps.sh ../octopus-fork ../hxdl-deps     # 只需一次, 约 2 分钟
cmake -S . -B build -G Ninja -DHXDL_DEPS_PREFIX=$PWD/../hxdl-deps
cmake --build build
./build/hxloli-studio
```

- 不给 `HXDL_DEPS_PREFIX` 时用系统的 freetype / harfbuzz / fontconfig, 能跑, 但不保证与博客逐字节一致
- 不要写作编辑器: `-DHXDL_WRITER=OFF`, 就不需要 QtWebEngine 与 npm (写作页只显示没有编译)
- 打 AppImage: `tools/package-appimage.sh`, 产物在 `build/`; CI 用的是同一套步骤 ([.github/workflows](.github/workflows))

## 命令行

```bash
hxloli-studio                      # 启动 (已在运行则叫出主窗口)
hxloli-studio --hidden             # 只开托盘与浮窗
hxloli-studio --toggle             # 播放/暂停, 也有 --next --prev --play <序号> --seek <毫秒>
hxloli-studio --lyrics-toggle      # 显示/隐藏桌面歌词, 也有 --lyrics-on --lyrics-off --lyrics-state; 打印之后的状态 on 或 off
hxloli-studio --list-outputs       # 列出显示器: 连接器, 厂商型号, EDID 摘要, 几何
hxloli-studio --pin HDMI-A-3 --anchor bottom --margin 0,80    # 用命令行钉到某块屏
hxloli-studio --layer overlay      # 放到 Overlay 层, 盖住全屏窗口
hxloli-studio --write              # 写作页, 见上面的 "博客写作客户端"
```

遥控命令 (`--toggle` 等) 交给已在运行的实例, 不需要图形会话, 在 tty, ssh, 快捷键脚本里都能用; 完整选项见 `hxloli-studio --help`

别的程序也可以直接连单实例套接字 (`QLocalSocket` 名 `hxloli-studio-$USER`, 一般是 `/tmp/hxloli-studio-$USER`) 写一行命令: `lyrics on`, `lyrics off`, `lyrics toggle` 与 `lyrics?` 都回一行 `on` 或 `off`. `lyrics watch` 是订阅: 连接不断, 先回当前一行 JSON `{title, prev, line, next, translation}` (没有歌词时 `{}`), 之后每换一句推一行, 桌面歌词隐藏时也照推; 歌词行由当前 ASS 按博客朴素歌词的规则还原. 桌面歌词是否显示也在 MPRIS Metadata 的 `hxloli:lyricsShown` (bool) 里, 一变就发 PropertiesChanged; [HX-Island](https://github.com/HengXin666/HX-Island) 的播放卡据此放「桌面歌词」开关, 并订阅 `lyrics watch` 在岛上显示当前歌词

## 常见问题

<details>
<summary><b>GNOME 或 X11 上能用吗?</b></summary>

播放器可以, 桌面歌词浮窗不行: 浮窗依赖 wlr-layer-shell, GNOME 的 Mutter 不实现它, X11 会话也没有它; 其它支持 layer-shell 的 Wayland 合成器 (Sway, Hyprland, niri 等) 协议上可用, 但没测过, 欢迎在 Issues 里反馈
</details>

<details>
<summary><b>AppImage 打不开, 提示 GLIBC_2.44 not found</b></summary>

AppImage 只能在 glibc 不旧于打包机的系统上运行, 打包机是最新的 Arch; 你的发行版 glibc 不够新时请从源码编译, 步骤见上
</details>

<details>
<summary><b>歌词从哪来?</b></summary>

两个来源: 博客曲库 [HXLoLi-Music](https://github.com/HengXin666/HXLoLi-Music) (音频, ASS 歌词, 字体按需下载并缓存在本地), 以及本地音乐文件夹里与歌曲同名的 `.ass` 文件; 也可以在博客网页上打开 "桌面歌词", 由网页把正在放的歌推过来
</details>

<details>
<summary><b>为什么不直接用系统的 libass?</b></summary>

博客用的是魔改的 libass 0.17.0 (VSFilterMod 扩展标签), 系统 libass 不认识这些标签, 排版也有差异; 想和网页上一模一样, 只能用同一份源码, 同一组依赖版本, 同样的编译开关原生编译一遍, 见 [技术详解 第 5 节](docs/how-it-works.md#5-渲染-与博客逐像素一致)
</details>

<details>
<summary><b>浮窗跑到别的屏了 / 不见了</b></summary>

不见了通常是钉住的那块屏没被认出来 (没插, 或 EDID 与型号都变了): 运行 `hxloli-studio --list-outputs` 看当前的屏, 再用 `--pin <连接器>` 重新钉一次, 或在托盘菜单里换屏; 附上 `--list-outputs` 的输出提 Issue 也行
</details>

<details>
<summary><b>省电, 均衡, 清晰三档差多少?</b></summary>

只在浮窗大到画布需要放大时才有差别: 画布按博客原尺寸渲染, 浮窗不大时三档放大倍数都是 1, 结果完全一样. 下表是按真实渲染路径离线跑 120 秒歌词, 24 fps, 单核占用:

| 浮窗尺寸 | 省电 (最多 1x) | 均衡 (最多 1.5x) | 清晰 (最多 3x) |
|---|---|---|---|
| 1014×275 | 10.1% | 9.9% | 9.6% |
| 1600×430 | 13.9% | 18.8% | 18.2% |
| 2560×690 | 15.8% | 25.7% | 55.6% |
| 3600×970 | 37.2% | 35.7% | 66.2% |

浮窗不大就用省电; 铺满半个屏以上又在意锐度时再开清晰

</details>

## 目录

```
src/app/        程序入口, 配置, 放置状态机 (controller), 歌词会话, 托盘, 命令行
src/window/     layer surface 浮窗: 每屏一张透明画布, 输入区域, 控制条
src/output/     显示器身份 (EDID) 与匹配
src/lyrics/     渲染线程: 调 render/ 出帧, 裁剪缩放
src/assets/     歌词资源下载与缓存 (ASS, 字体, 贴图)
src/bridge/     与博客网页通信的 WebSocket 服务与协议
src/sync/       播放时钟 (外推与平滑)
src/player/     播放器 (QMediaPlayer, FFmpeg 后端)
src/library/    博客曲库与本地曲库
src/ui/         QML 主窗口, 性能与缓存统计
src/write/      写作页的本机一侧: 配置, 新建, 精确预览, 发布, VSCode 设置; web/ 是编辑器与预览的网页
render/         fork 的 libass + renderBlend 原生构建与一致性测试
tools/          AppImage 打包, 写作网页打包, 图标生成, 图解生成 (diagrams/)
docs/           技术详解, 设计文档, 发布说明, 图解
site/           项目主页 (GitHub Pages)
```

## 参与

欢迎提 Issue 和 PR: 开发环境, 代码风格与提交格式见 [CONTRIBUTING.md](CONTRIBUTING.md), 版本变化见 [CHANGELOG.md](CHANGELOG.md), 安全问题请按 [SECURITY.md](SECURITY.md) 私下报告; 参与即表示同意遵守 [行为准则](CODE_OF_CONDUCT.md)

## 关于作者

我是 Heng_Xin, 写 C++, 喜欢动画, 音乐和 ASS 特效字幕; [HXLoLi](https://github.com/HengXin666/HXLoLi) 是我的博客 (C++ 与计算机基础笔记, 追番记录, 带特效歌词的播放器), [HXLoLi-Music](https://github.com/HengXin666/HXLoLi-Music) 是它的曲库, [HX-Music](https://github.com/HengXin666/HX-Music) 是更早的 Qt 音乐客户端, 这个项目的浮窗交互就来自那里

看板娘: <ruby>最后之作<rt>Last Order</rt></ruby>; 喜欢的话点个 ⭐ 吧

## 致谢与许可

- [libass](https://github.com/libass/libass) (ISC) 与 [JavascriptSubtitlesOctopus](https://github.com/libass/JavascriptSubtitlesOctopus) (MIT), 本项目使用 [HengXin666 的 fork](https://github.com/HengXin666/JavascriptSubtitlesOctopus)
- [layer-shell-qt](https://invent.kde.org/plasma/layer-shell-qt), [Qt](https://www.qt.io/) (LGPL), [TagLib](https://taglib.org/), FFmpeg
- 浮窗控制条图标与交互取自 [HX-Music](https://github.com/HengXin666/HX-Music)

本项目以 [Apache-2.0](./LICENSE) 发布; AppImage 内附带的第三方库遵循各自的许可证
