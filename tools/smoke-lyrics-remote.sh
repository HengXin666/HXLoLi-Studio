#!/bin/sh
# 冒烟: 真的 hxloli-studio 离屏跑在自己的会话总线上, 经单实例套接字开关桌面歌词, 核对命令行的回答与 MPRIS Metadata 的
# hxloli:lyricsShown. 用法: tools/smoke-lyrics-remote.sh build/hxloli-studio (在 dbus-run-session 里自己起总线)
set -eu
bin=$(realpath "${1:-build/hxloli-studio}")
if [ -z "${HXDL_SMOKE_BUS:-}" ]; then
    HXDL_SMOKE_BUS=1 exec dbus-run-session -- "$0" "$bin"
fi
tmp=$(mktemp -d)
export XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache" XDG_DATA_HOME="$tmp/data" HOME="$tmp/home"
export QT_QPA_PLATFORM=offscreen USER="smoke$$"
mkdir -p "$HOME"
"$bin" --hidden --no-tray >"$tmp/studio.log" 2>&1 &
pid=$!
mon=
trap 'kill $pid $mon 2>/dev/null; wait $pid 2>/dev/null || true; rm -rf "$tmp"' EXIT

i=0
until "$bin" --lyrics-state >/dev/null 2>&1; do
    i=$((i + 1))
    [ $i -lt 100 ] || { echo "studio did not come up"; cat "$tmp/studio.log"; exit 1; }
    sleep 0.2
done

# PropertiesChanged 要带上新值, 灵动岛靠它而不是轮询
stdbuf -oL gdbus monitor --session --dest org.mpris.MediaPlayer2.hxloli_studio >"$tmp/monitor.log" 2>&1 &
mon=$!
sleep 0.5

meta() {
    gdbus call --session --dest org.mpris.MediaPlayer2.hxloli_studio --object-path /org/mpris/MediaPlayer2 \
        --method org.freedesktop.DBus.Properties.Get org.mpris.MediaPlayer2.Player Metadata |
        grep -o "'hxloli:lyricsShown': <[a-z]*>" | grep -o '<[a-z]*>' | tr -d '<>'
}
expect() { # <实际> <期望> <说明>
    if [ "$1" != "$2" ]; then
        echo "FAIL $3: got '$1', want '$2'"
        cat "$tmp/studio.log"
        exit 1
    fi
    echo "ok   $3: $1"
}

expect "$("$bin" --lyrics-off)" off "--lyrics-off"
expect "$("$bin" --lyrics-state)" off "--lyrics-state"
expect "$(meta)" false "Metadata after off"
expect "$("$bin" --lyrics-on)" on "--lyrics-on"
expect "$("$bin" --lyrics-on)" on "--lyrics-on again"
expect "$(meta)" true "Metadata after on"
expect "$("$bin" --lyrics-toggle)" off "--lyrics-toggle"
expect "$(meta)" false "Metadata after toggle"
sleep 0.5
expect "$(grep -c 'hxloli:lyricsShown' "$tmp/monitor.log")" 3 "PropertiesChanged carrying hxloli:lyricsShown"
