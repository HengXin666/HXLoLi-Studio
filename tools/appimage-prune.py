#!/usr/bin/env python3
"""瘦身 AppDir: 删掉 linuxdeploy-plugin-qt 顺手带进来但本程序用不到的插件与 QML 模块, 再删掉没有任何 ELF 引用的库;
最后把 linuxdeploy 改过 rpath 的系统库与插件换回系统原件: 它自带的 patchelf 处理 Arch 库的 .relr.dyn 会写坏文件,
加载时在 ld.so 里崩. 原件没有 rpath, 由 AppRun 设 LD_LIBRARY_PATH 找到 usr/lib

用法: tools/appimage-prune.py <AppDir>
"""
import shutil
import subprocess
import sys
from pathlib import Path

# 留下的图片格式: 封面 jpg/png/webp, 图标 svg
KEEP_IMAGEFORMATS = {"libqgif.so", "libqico.so", "libqjpeg.so", "libqsvg.so", "libqwebp.so"}
# 输入法: 输入框要能打中文; 缺哪个就打包失败, 不发打不了中文的包
KEEP_INPUTCONTEXTS = {"libcomposeplatforminputcontextplugin.so", "libfcitx5platforminputcontextplugin.so",
                      "libibusplatforminputcontextplugin.so"}
# 本程序的 QML 用到 QtQuick, Controls (Basic), Layouts, Dialogs, Shapes, Window; Dialogs 的 Quick 实现要 Qt.labs.folderlistmodel;
# HX-UI-Qt (HxUi) 的 QML 用到 QtQuick, Controls (Basic), Layouts, Shapes, Effects, Window, QtCore;
# 写作页的 WriteView.qml 用 QtWebEngine 与 QtWebChannel
DROP_QML = ["QtQuick/VirtualKeyboard", "QtQuick/Timeline", "QtQuick/VectorImage", "QtQuick/Particles",
            "QtQuick/LocalStorage", "QtQuick/Pdf", "QtQuick/Scene2D", "QtQuick/Scene3D",
            "QtQuick/Controls/Fusion", "QtQuick/Controls/Imagine", "QtQuick/Controls/Material",
            "QtQuick/Controls/Universal", "QtQuick/Controls/FluentWinUI3", "QtQuick/Controls/iOS",
            "QtQuick/Controls/macOS", "QtQuick/Controls/Windows", "QtQuick/NativeStyle", "QtQuick/tooling",
            "QtQuick/Studio", "QtQuick3D", "Qt3D", "QtTest", "QtWebView", "QtPositioning", "QtLocation",
            "QtSensors", "QtCharts", "QtDataVisualization", "QtGraphs", "QtTextToSpeech", "QtRemoteObjects",
            "QtScxml", "QtWebSockets", "QtMultimedia"]


def elf(p: Path) -> bool:
    try:
        with p.open("rb") as f:
            return f.read(4) == b"\x7fELF"
    except OSError:
        return False


def needed(p: Path) -> list[str]:
    out = subprocess.run(["readelf", "-d", str(p)], capture_output=True, text=True).stdout
    return [l.split("[", 1)[1].split("]", 1)[0] for l in out.splitlines() if "(NEEDED)" in l]


def main() -> None:
    usr = Path(sys.argv[1]) / "usr"
    plugins = usr / "plugins"
    for p in (plugins / "imageformats").glob("*.so"):
        if p.name not in KEEP_IMAGEFORMATS:
            p.unlink()
    contexts = plugins / "platforminputcontexts"
    missing = sorted(n for n in KEEP_INPUTCONTEXTS if not (contexts / n).exists())
    if missing:
        sys.exit(f"missing input method plugins: {', '.join(missing)} (fcitx5 comes from the fcitx5-qt package)")
    for p in contexts.glob("*.so"):
        if p.name not in KEEP_INPUTCONTEXTS:
            p.unlink()
    # 不走 X11: linuxdeploy-plugin-qt 默认也会带 xcb 平台与它的 GL 集成, 删掉
    (plugins / "platforms" / "libqxcb.so").unlink(missing_ok=True)
    shutil.rmtree(plugins / "xcbglintegrations", ignore_errors=True)
    # 只用 FFmpeg 后端; GStreamer 插件会拖进 GTK 一套库, 与系统的混用时在 dlopen 里崩
    (plugins / "multimedia" / "libgstreamermediaplugin.so").unlink(missing_ok=True)
    # QtWebEngine 依赖带进来的定位插件用不到; 语言包只留中英
    shutil.rmtree(plugins / "position", ignore_errors=True)
    for p in (usr / "translations" / "qtwebengine_locales").glob("*.pak"):
        if p.name not in {"zh-CN.pak", "en-US.pak"}:
            p.unlink()
    for rel in DROP_QML:
        shutil.rmtree(usr / "qml" / rel, ignore_errors=True)

    # 从程序, 插件, QML 插件出发算库的闭包; 闭包外的库删掉
    lib = usr / "lib"
    libs = {p.name: p for p in lib.iterdir() if p.is_file() or p.is_symlink()}
    # usr/lib 顶层是被收进来的库; 子目录 (写作插件) 与 libexec 是起点
    roots = [p for p in usr.rglob("*") if p.is_file() and p.parent != lib and elf(p)]
    keep: set[str] = set()
    todo = [n for r in roots for n in needed(r)]
    while todo:
        n = todo.pop()
        if n in keep or n not in libs:
            continue
        keep.add(n)
        todo += needed(libs[n].resolve())
    dropped = 0
    for name, p in libs.items():
        if name not in keep:
            p.unlink()
            dropped += 1
    print(f"pruned: {dropped} libs dropped, {len(keep)} kept")

    restored = 0
    origins = [(lib, [Path("/usr/lib"), Path("/usr/lib64")]), (plugins, [Path("/usr/lib/qt6/plugins")]),
               (usr / "qml", [Path("/usr/lib/qt6/qml")]), (usr / "libexec", [Path("/usr/lib/qt6")])]
    for base, sys_dirs in origins:
        if not base.exists():
            continue
        for p in base.rglob("*"):
            if p.is_symlink() or not p.is_file() or not elf(p):
                continue
            rel = p.name if base == lib else p.relative_to(base)
            for d in sys_dirs:
                src = d / rel
                if src.exists():
                    shutil.copy2(src.resolve(), p)
                    restored += 1
                    break
    print(f"restored {restored} pristine system files")


if __name__ == "__main__":
    main()
