#!/bin/sh
# 离屏截图: 主窗口在暗色与亮色下的曲库页与设置页, 存到 <目录>/<主题>-<页>.png (PR 的前后对比). 自己起会话总线
# 用法: tools/shots.sh build/hxloli-studio shots
set -eu
bin=$(realpath "${1:-build/hxloli-studio}")
out=$(realpath -m "${2:-shots}")
if [ -z "${HXDL_SHOT_BUS:-}" ]; then
    HXDL_SHOT_BUS=1 exec dbus-run-session -- "$0" "$bin" "$out"
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache" XDG_DATA_HOME="$tmp/data" HOME="$tmp/home"
export QT_QPA_PLATFORM=offscreen HXDL_SHOT_DIR="$out" USER="shots$$"
mkdir -p "$HOME" "$out"
timeout 90 "$bin" --no-tray 2>&1 | tee "$tmp/log" || echo "studio exited with $?"
# 本程序 QML 的报错单独列出, CI 日志里一眼能看到
grep -E "qrc:/qt/qml/HxMusic/.*(Error|error|is not a type|Cannot assign|Unable to assign|not defined|Non-existent)" "$tmp/log" | sed 's/^/QML: /' || echo "QML: 无报错"
ls -l "$out"
