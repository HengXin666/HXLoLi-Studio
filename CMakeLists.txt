cmake_minimum_required(VERSION 3.25)
project(hxloli-studio VERSION 1.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Widgets Network DBus WebSockets Multimedia Qml Quick QuickControls2 Svg)
qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)
find_package(ZLIB REQUIRED)
find_package(LayerShellQt 6 REQUIRED)
find_package(KF6StatusNotifierItem 6 REQUIRED)

# HX-UI-Qt: 共用的 HX 组件库与主题令牌 (QML 模块 HxUi, 静态库); 固定 tag, 不跟分支
# 本地联调: -DFETCHCONTENT_SOURCE_DIR_HXUIQT=<HX-UI-Qt 检出>
include(FetchContent)
FetchContent_Declare(HxUiQt
    GIT_REPOSITORY https://github.com/HengXin666/HX-UI-Qt.git
    GIT_TAG        v0.3.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(HxUiQt)

add_library(hxdl_output STATIC
    src/output/output_identity.cpp
    src/output/output_identity.h
)
target_include_directories(hxdl_output PUBLIC src)
target_link_libraries(hxdl_output PUBLIC Qt6::Gui)

add_library(hxdl_window STATIC
    src/window/overlay_hub.cpp
    src/window/overlay_hub.h
    src/window/overlay_window.cpp
    src/window/overlay_window.h
)
target_include_directories(hxdl_window PUBLIC src)
target_link_libraries(hxdl_window PUBLIC Qt6::Gui Qt6::Svg LayerShellQt::Interface)

# 渲染: fork libass + renderBlend (见 render/RESULTS.md); 需要 -DHXDL_DEPS_PREFIX=<build-fork-deps.sh 的前缀> 才与博客逐字节一致
set(HXDL_RENDER_TOOLS OFF CACHE BOOL "")
add_subdirectory(render)

add_library(hxdl_lyrics STATIC
    src/bridge/protocol.cpp
    src/bridge/protocol.h
    src/bridge/bridge_server.cpp
    src/bridge/bridge_server.h
    src/sync/playback_clock.cpp
    src/sync/playback_clock.h
    src/assets/asset_cache.cpp
    src/assets/asset_cache.h
    src/assets/blog_paths.cpp
    src/assets/fetcher.cpp
    src/assets/fetcher.h
    src/assets/track_loader.cpp
    src/assets/track_loader.h
    src/lyrics/crop.cpp
    src/lyrics/crop.h
    src/lyrics/lyric_feed.cpp
    src/lyrics/lyric_feed.h
    src/lyrics/plain_lyrics.cpp
    src/lyrics/plain_lyrics.h
    src/lyrics/render_worker.cpp
    src/lyrics/render_worker.h
)
target_include_directories(hxdl_lyrics PUBLIC src)
target_link_libraries(hxdl_lyrics PUBLIC Qt6::Gui Qt6::Network Qt6::WebSockets ZLIB::ZLIB hxdl_render)

add_library(hxdl_player STATIC
    src/library/library.cpp
    src/library/library.h
    src/library/local_index.cpp
    src/library/local_scan.cpp
    src/library/local_scan.h
    src/player/player.cpp
    src/player/player.h
    src/player/level_meter.cpp
    src/player/level_meter.h
    src/ui/track_model.cpp
    src/ui/track_model.h
)
target_include_directories(hxdl_player PUBLIC src)
# 本地歌曲的标签与内嵌封面
find_package(taglib 2 REQUIRED)
target_link_libraries(hxdl_player PUBLIC hxdl_lyrics Qt6::Multimedia Qt6::Network TagLib::tag)
target_compile_options(hxdl_player PRIVATE -Wall -Wextra)

# 自更新 (AppImage): 版本比较, 校验, 原地替换与网络流程
add_library(hxdl_update STATIC
    src/update/github.cpp
    src/update/github.h
    src/update/installer.cpp
    src/update/installer.h
    src/update/updater.cpp
    src/update/updater.h
    src/update/version.cpp
    src/update/version.h
)
target_include_directories(hxdl_update PUBLIC src)
target_link_libraries(hxdl_update PUBLIC Qt6::Core Qt6::Network)
target_compile_options(hxdl_update PRIVATE -Wall -Wextra)

# 写作页的本机一侧: 文件, 配置, 新建, 发布, 精确预览, snippets, VSCode 编辑器设置与主题; 不依赖 QtWebEngine
add_library(hxdl_write STATIC
    src/write/blog_render.cpp
    src/write/blog_render.h
    src/write/entries.cpp
    src/write/entries.h
    src/write/exact_preview.cpp
    src/write/exact_preview.h
    src/write/git_repo.cpp
    src/write/git_repo.h
    src/write/git_status.cpp
    src/write/git_status.h
    src/write/posts.cpp
    src/write/posts.h
    src/write/proc.cpp
    src/write/proc.h
    src/write/publisher.cpp
    src/write/publisher.h
    src/write/relink.cpp
    src/write/relink.h
    src/write/snippets.cpp
    src/write/snippets.h
    src/write/vscode_settings.cpp
    src/write/vscode_settings.h
    src/write/vscode_theme.cpp
    src/write/vscode_theme.h
    src/write/write_config.cpp
    src/write/write_config.h
    src/write/writer.cpp
    src/write/writer.h
    src/write/writer_files.cpp
    src/write/writer_vscode.cpp
)
target_include_directories(hxdl_write PUBLIC src)
target_link_libraries(hxdl_write PUBLIC Qt6::Gui Qt6::Network)
target_compile_options(hxdl_write PRIVATE -Wall -Wextra)

add_executable(hxloli-studio
    src/app/main.cpp
    src/app/app.cpp
    src/app/app.h
    src/app/app_names.h
    src/app/cli.cpp
    src/app/cli.h
    src/app/config.cpp
    src/app/config.h
    src/app/controller.cpp
    src/app/controller.h
    src/app/lyrics_session.cpp
    src/app/lyrics_session.h
    src/app/migrate.cpp
    src/app/migrate.h
    src/app/remote.cpp
    src/app/remote.h
    src/app/shots.cpp
    src/app/shots.h
    src/app/tray.cpp
    src/app/tray.h
    src/mpris/mpris.cpp
    src/mpris/mpris.h
    src/mpris/adaptors.cpp
    src/mpris/adaptors.h
    src/ui/perf_monitor.cpp
    src/ui/perf_monitor.h
    src/ui/perf_trace.cpp
    src/ui/perf_trace.h
    src/ui/cache_info.cpp
    src/ui/cache_info.h
)

# 写作编辑器 (QtWebEngine): 只有 WriteView.qml import 它, 写作页第一次打开时由 QML 引擎加载, 主程序不链接;
# 网页依赖由 npm 按 package-lock 取, 运行时离线
option(HXDL_WRITER "build the writer page editor (QtWebEngine QML view + offline web assets)" ON)
set(HXDL_WRITER_QML)
if(HXDL_WRITER)
    find_package(Qt6 6.10 REQUIRED COMPONENTS WebEngineQuick WebChannelQuick)
    set(HXDL_WRITER_QML src/ui/WriteView.qml)
endif()

# 主窗口 (QML), 资源前缀 qrc:/qt/qml/HxMusic/
set_source_files_properties(src/ui/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(hxloli-studio
    URI HxMusic
    VERSION 1.0
    QML_FILES
        src/ui/Main.qml
        src/ui/Theme.qml
        src/ui/IconButton.qml
        src/ui/ThinSlider.qml
        src/ui/ToolTipLite.qml
        src/ui/AboutDialog.qml
        src/ui/TitleBar.qml
        src/ui/TrackRow.qml
        src/ui/NowPlaying.qml
        src/ui/NavItem.qml
        src/ui/Cover.qml
        src/ui/Badge.qml
        src/ui/PlayerBar.qml
        src/ui/PerfPage.qml
        src/ui/Sparkline.qml
        src/ui/FolderPicker.qml
        src/ui/OptionMenu.qml
        src/ui/MarqueeText.qml
        src/ui/UpdateStatus.qml
        src/ui/PillButton.qml
        src/ui/ToggleSwitch.qml
        src/ui/SettingCard.qml
        src/ui/SettingRow.qml
        src/ui/SettingToggle.qml
        src/ui/FieldBox.qml
        src/ui/HxPopup.qml
        src/ui/Toast.qml
        src/ui/WritePage.qml
        src/ui/WriteTree.qml
        src/ui/ImageHoverCard.qml
        src/ui/WriteTools.qml
        src/ui/MiniPlayer.qml
        src/ui/WriterSettings.qml
        src/ui/NewPostDialog.qml
        src/ui/ConfirmDialog.qml
        src/ui/PublishDialog.qml
        src/ui/PerfScript.qml
        src/ui/NavPane.qml
        src/ui/SlideToggle.qml
        ${HXDL_WRITER_QML}
    # 让 qmlcachegen 与 qmllint 认得 import HxUi
    IMPORT_PATH ${hxuiqt_BINARY_DIR}/qml
)
# 图标是看板娘 Q版, 登记在 HX-Home wiki/shared/app-icons.md
qt_add_resources(hxloli-studio "icons"
    PREFIX "/icons"
    BASE assets/icons
    FILES assets/icons/hxloli-studio.png
)
# 浮窗控制条图标, 取自 HX-Music (HX-Music-Client/resources/icons)
qt_add_resources(hxloli-studio "overlay-icons"
    PREFIX "/overlay"
    BASE assets/overlay
    FILES
        assets/overlay/previous.svg assets/overlay/play.svg assets/overlay/pause.svg assets/overlay/next.svg
        assets/overlay/reset.svg assets/overlay/back.svg assets/overlay/enter.svg assets/overlay/lock.svg
        assets/overlay/unlock.svg assets/overlay/center.svg assets/overlay/up.svg assets/overlay/restore.svg
        assets/overlay/close.svg
)

target_link_libraries(hxloli-studio PRIVATE
    hxdl_output
    hxdl_window
    hxdl_lyrics
    hxdl_player
    hxdl_update
    hxdl_write
    Qt6::Widgets
    Qt6::DBus
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    KF6::StatusNotifierItem
)
hxui_link(hxloli-studio)
# HxUi 公开的头文件目录里也有 update/updater.h: 本程序的 src 排在最前, 用的仍是 src/update
target_include_directories(hxloli-studio BEFORE PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_options(hxloli-studio PRIVATE -Wall -Wextra)
target_compile_options(hxdl_lyrics PRIVATE -Wall -Wextra)
# fork 的 fontconfig/freetype/harfbuzz 静态库不导出: Qt 自己用系统的那份, 两边互不串
target_link_options(hxloli-studio PRIVATE -Wl,--exclude-libs,ALL)
target_compile_definitions(hxloli-studio PRIVATE PROJECT_VERSION="${PROJECT_VERSION}")

install(TARGETS hxloli-studio RUNTIME DESTINATION bin)

option(HXDL_TESTS "build unit tests (ctest)" ON)
if(HXDL_TESTS)
    find_package(Qt6 6.10 REQUIRED COMPONENTS Test)
    enable_testing()
    add_executable(test_update tests/test_update.cpp)
    target_link_libraries(test_update PRIVATE hxdl_update Qt6::Test)
    add_test(NAME update COMMAND test_update)
    add_executable(test_update_github tests/test_update_github.cpp)
    target_link_libraries(test_update_github PRIVATE hxdl_update Qt6::Test)
    add_test(NAME update_github COMMAND test_update_github)
    add_executable(test_vscode_settings tests/test_vscode_settings.cpp)
    target_link_libraries(test_vscode_settings PRIVATE hxdl_write Qt6::Test)
    add_test(NAME vscode_settings COMMAND test_vscode_settings)
    add_executable(test_write_tree tests/test_write_tree.cpp)
    target_link_libraries(test_write_tree PRIVATE hxdl_write Qt6::Test)
    add_test(NAME write_tree COMMAND test_write_tree)
    add_executable(test_write_assets tests/test_write_assets.cpp)
    target_link_libraries(test_write_assets PRIVATE hxdl_write Qt6::Test)
    add_test(NAME write_assets COMMAND test_write_assets)
    add_executable(test_write_relink tests/test_write_relink.cpp)
    target_link_libraries(test_write_relink PRIVATE hxdl_write Qt6::Test)
    add_test(NAME write_relink COMMAND test_write_relink)
    add_executable(test_git_status tests/test_git_status.cpp)
    target_link_libraries(test_git_status PRIVATE hxdl_write Qt6::Test)
    add_test(NAME git_status COMMAND test_git_status)
    add_executable(test_lyric_cache tests/test_lyric_cache.cpp)
    target_link_libraries(test_lyric_cache PRIVATE hxdl_lyrics Qt6::Test)
    add_test(NAME lyric_cache COMMAND test_lyric_cache)
    add_executable(test_remote tests/test_remote.cpp src/app/remote.cpp src/app/remote.h)
    target_include_directories(test_remote PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(test_remote PRIVATE Qt6::Network Qt6::Test)
    add_test(NAME remote COMMAND test_remote)
    add_executable(test_plain_lyrics tests/test_plain_lyrics.cpp)
    target_link_libraries(test_plain_lyrics PRIVATE hxdl_lyrics Qt6::Test)
    add_test(NAME plain_lyrics COMMAND test_plain_lyrics)
    find_program(HXDL_NODE node)
    if(HXDL_NODE)
        add_test(NAME snippets COMMAND ${HXDL_NODE} --test ${CMAKE_SOURCE_DIR}/tests/snippets.test.mjs)
        add_test(NAME git_diff COMMAND ${HXDL_NODE} --test ${CMAKE_SOURCE_DIR}/tests/git_diff.test.mjs)
        add_test(NAME link_paths COMMAND ${HXDL_NODE} --test ${CMAKE_SOURCE_DIR}/tests/link_paths.test.mjs)
    endif()
endif()

if(HXDL_WRITER)
    find_program(HXDL_NPM npm REQUIRED)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(HXDL_WEB_SRC ${CMAKE_SOURCE_DIR}/src/write/web)
    set(HXDL_WEB_NPM ${CMAKE_BINARY_DIR}/write-npm)
    set(HXDL_WEB_OUT ${CMAKE_BINARY_DIR}/share/hxloli-studio/write)
    file(GLOB HXDL_WEB_FILES CONFIGURE_DEPENDS ${HXDL_WEB_SRC}/*.html ${HXDL_WEB_SRC}/*.js ${HXDL_WEB_SRC}/*.css
         ${CMAKE_SOURCE_DIR}/src/write/node/*.mjs)
    add_custom_command(
        OUTPUT ${HXDL_WEB_NPM}/node_modules/.package-lock.json
        COMMAND ${CMAKE_COMMAND} -E make_directory ${HXDL_WEB_NPM}
        COMMAND ${CMAKE_COMMAND} -E copy ${HXDL_WEB_SRC}/package.json ${HXDL_WEB_SRC}/package-lock.json ${HXDL_WEB_NPM}
        COMMAND ${HXDL_NPM} ci --ignore-scripts --no-audit --no-fund --loglevel=error
        WORKING_DIRECTORY ${HXDL_WEB_NPM}
        DEPENDS ${HXDL_WEB_SRC}/package.json ${HXDL_WEB_SRC}/package-lock.json
        COMMENT "npm ci (writer web deps)"
    )
    add_custom_command(
        OUTPUT ${HXDL_WEB_OUT}/index.html
        COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tools/stage-write-web.py ${HXDL_WEB_SRC} ${HXDL_WEB_NPM}/node_modules ${HXDL_WEB_OUT}
        DEPENDS ${HXDL_WEB_NPM}/node_modules/.package-lock.json ${HXDL_WEB_FILES} ${CMAKE_SOURCE_DIR}/tools/stage-write-web.py
        COMMENT "stage writer web assets"
    )
    add_custom_target(hxdl-write-web ALL DEPENDS ${HXDL_WEB_OUT}/index.html)
    add_dependencies(hxloli-studio hxdl-write-web)
    install(DIRECTORY ${HXDL_WEB_OUT} DESTINATION share/hxloli-studio)
endif()
install(FILES assets/hxloli-studio.desktop DESTINATION share/applications)
install(DIRECTORY assets/icons/hicolor DESTINATION share/icons)
