#!/usr/bin/env bash
# 打 AppImage: cmake install 到 AppDir, linuxdeploy (+ qt 插件) 收 Qt 与系统库, 补 layer-shell, wayland 插件与写作页的 QtWebEngine 运行文件
# 用法: tools/package-appimage.sh   产物在 build/HXLoLi_Studio-<版本>-x86_64.AppImage
# 注意: AppImage 只能在 glibc 不旧于打包机的发行版上运行 (在 Arch 上打的要求较新的系统)
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
BUILD=$ROOT/build
APPDIR=$BUILD/AppDir
TOOLS=${HXDL_APPIMAGE_TOOLS:-$HOME/.cache/hxloli-studio-build}
QT_PLUGINS=$(qtpaths6 --query QT_INSTALL_PLUGINS 2>/dev/null || echo /usr/lib/qt6/plugins)
QT_LIBEXECS=$(qmake6 -query QT_INSTALL_LIBEXECS 2>/dev/null || echo /usr/lib/qt6)
QT_DATA=$(qmake6 -query QT_INSTALL_DATA 2>/dev/null || echo /usr/share/qt6)
QT_TRANSLATIONS=$(qmake6 -query QT_INSTALL_TRANSLATIONS 2>/dev/null || echo /usr/share/qt6/translations)

mkdir -p "$TOOLS"
for t in linuxdeploy/linuxdeploy linuxdeploy/linuxdeploy-plugin-qt AppImage/appimagetool; do
    f=$TOOLS/${t#*/}-x86_64.AppImage
    if [ ! -s "$f" ]; then
        curl -sSfL -o "$f" "https://github.com/$t/releases/download/continuous/${t#*/}-x86_64.AppImage"
        chmod +x "$f"
    fi
done

cmake --build "$BUILD"
VERSION=$(grep -oP 'project\(hxloli-studio VERSION \K[0-9.]+' "$ROOT/CMakeLists.txt")
rm -rf "$APPDIR"
DESTDIR=$APPDIR cmake --install "$BUILD" --prefix /usr >/dev/null

# linuxdeploy-plugin-qt 不认识 layer-shell 的 shell integration 插件, 也不带 Wayland 的 EGL 集成 (QML 要用),
# 自己放进去, 依赖交给 linuxdeploy 收
for d in wayland-shell-integration/liblayer-shell.so wayland-graphics-integration-client/libqt-plugin-wayland-egl.so; do
    mkdir -p "$APPDIR/usr/plugins/$(dirname "$d")"
    cp "$QT_PLUGINS/$d" "$APPDIR/usr/plugins/$d"
done

# 写作页 (QtWebEngine): 子进程, 资源包与中英文语言包; 路径由 AppRun 的 QTWEBENGINE_* 变量给出;
# QML 模块 QtWebEngine 与 QtWebChannel 由 linuxdeploy-plugin-qt 按 WriteView.qml 的 import 收
WRITER=
if [ -f "$APPDIR/usr/share/hxloli-studio/write/index.html" ]; then
    install -Dm755 "$QT_LIBEXECS/QtWebEngineProcess" "$APPDIR/usr/libexec/QtWebEngineProcess"
    mkdir -p "$APPDIR/usr/resources" "$APPDIR/usr/translations/qtwebengine_locales"
    cp "$QT_DATA"/resources/qtwebengine_resources*.pak "$QT_DATA"/resources/v8_context_snapshot.bin "$APPDIR/usr/resources/"
    cp "$QT_DATA"/resources/icudtl.dat "$APPDIR/usr/resources/" 2>/dev/null || true
    cp "$QT_TRANSLATIONS"/qtwebengine_locales/{zh-CN,en-US}.pak "$APPDIR/usr/translations/qtwebengine_locales/"
    WRITER=1
fi

export PATH=$TOOLS:$PATH
export QMAKE=${QMAKE:-qmake6}
# HX-UI-Qt 静态链接, 它的 QML import 的 Qt 模块 (Effects, Shapes, QtCore 等) 本程序的 QML 不一定写到: 一起扫, 才会被收进来
# 源码位置取 CMake 缓存, 用 -DFETCHCONTENT_SOURCE_DIR_HXUIQT 联调本地检出时也对
HXUI_QML=$(sed -n 's/^HxUiQt_SOURCE_DIR:STATIC=//p' "$BUILD/CMakeCache.txt")/src/qml
[ -d "$HXUI_QML" ] || { echo "missing HX-UI-Qt QML sources: $HXUI_QML" >&2; exit 1; }
export QML_SOURCES_PATHS=$ROOT/src/ui:$HXUI_QML
# 只带 Wayland 平台: 不走 X11 (输入法见 src/app/main.cpp 的 preferWaylandInput)
export EXTRA_PLATFORM_PLUGINS="libqwayland.so"
export EXTRA_QT_MODULES="svg;waylandclient"
OUTPUT=$BUILD/HXLoLi_Studio-$VERSION-x86_64.AppImage
export APPIMAGE_EXTRACT_AND_RUN=1
# linuxdeploy 自带的 strip 认不出 Arch 库的 .relr.dyn 段
export NO_STRIP=1
cd "$BUILD"
LD=("$TOOLS/linuxdeploy-x86_64.AppImage" --appdir "$APPDIR"
    --desktop-file "$APPDIR/usr/share/applications/hxloli-studio.desktop"
    --icon-file "$APPDIR/usr/share/icons/hicolor/256x256/apps/hxloli-studio.png")
EXTRA=()
[ -n "$WRITER" ] && EXTRA=(--deploy-deps-only "$APPDIR/usr/libexec")
"${LD[@]}" --deploy-deps-only "$APPDIR/usr/plugins/wayland-shell-integration" \
    --deploy-deps-only "$APPDIR/usr/plugins/wayland-graphics-integration-client" "${EXTRA[@]}" --plugin qt
python3 "$ROOT/tools/appimage-prune.py" "$APPDIR"
rm -f "$APPDIR/AppRun"
install -m 755 "$ROOT/assets/AppRun" "$APPDIR/AppRun"
# 直接用 appimagetool 打包: 再跑一次 linuxdeploy 会重新 patchelf, 把换回的原件又写坏
"$TOOLS/appimagetool-x86_64.AppImage" --no-appstream "$APPDIR" "$OUTPUT" >/dev/null
ls -la "$OUTPUT"
