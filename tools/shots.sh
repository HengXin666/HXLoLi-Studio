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
timeout 90 "$bin" --no-tray || echo "studio exited with $?"
ls -l "$out"
