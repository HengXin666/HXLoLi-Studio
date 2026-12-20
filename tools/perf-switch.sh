#!/usr/bin/env bash
# 量首屏与 音乐/写作 切换的帧: 造 N 首本地歌 (同一个音频文件的硬链接), 用隔离的配置与缓存跑一遍性能脚本, 打印记录
# 用法: tools/perf-switch.sh <hxloli-studio 可执行文件> <带内嵌封面的音频文件> [N=3000] [--cold] [--covers=K]
#   --cold          先清掉隔离缓存 (曲库, 本地扫描索引, 缩略图), 量冷启动; 不加时复用上一轮的缓存
#   --covers=K      用 ffmpeg 做 K 份内嵌封面各不相同的副本, 第 i 首用第 i%K 份 (相邻的行封面不同, 量最坏的解码);
#                   不加时所有歌同一张封面
#   窗口开在脚本自己起的无头 KWin (kwin_wayland --virtual) 里, 不出现在正在用的桌面上; HXS_PERF_DISPLAY=<socket> 改用已有的合成器
#   HXDL_PERF_SHOT_DIR=<dir>  脚本在写作页与音乐页各存一张主窗口截图 (write.png, music.png);
#                             另设 HXDL_PERF_SHOT_AFTER=<ms> 时启动后过这么久再存 after.png
#   HXS_PERF_WRITE_JSON=<write.json>  复制进隔离配置, 写作页打开真实的博客仓库 (默认没有仓库)
set -euo pipefail

bin=${1:?usage: perf-switch.sh <binary> <audio-file> [N] [--cold]}
audio=${2:?usage: perf-switch.sh <binary> <audio-file> [N] [--cold]}
shift 2
n=3000
cold=0
covers=0
for a in "$@"; do
    case $a in
    --cold) cold=1 ;;
    --covers=*) covers=${a#--covers=} ;;
    *) n=$a ;;
    esac
done

root=/tmp/hxs-perf
music=$root/music
ext=${audio##*.}
app=hxloli-studio
export XDG_CONFIG_HOME=$root/config XDG_CACHE_HOME=$root/cache XDG_DATA_HOME=$root/data XDG_STATE_HOME=$root/state
mkdir -p "$root" "$XDG_CONFIG_HOME/$app" "$XDG_CACHE_HOME" "$XDG_DATA_HOME" "$XDG_STATE_HOME"
((cold)) && rm -rf "${XDG_CACHE_HOME:?}/$app"

# 曲目数或源文件变了才重建; 硬链接要同一文件系统, 先把源文件拷进来
stamp="$n $covers $(stat -c '%s %Y' "$audio") $audio"
if [[ ! -f $music/.stamp || $(cat "$music/.stamp") != "$stamp" ]]; then
    rm -rf "$music"
    mkdir -p "$music"
    rm -f "$root"/source*."$ext"
    cp "$audio" "$root/source.$ext"
    for ((k = 0; k < covers; k++)); do
        # 每份一张纯色封面, 颜色不同内容就不同
        ffmpeg -v error -y -f lavfi -i "color=c=0x$(printf '%06x' $((k * 2654435761 % 16777216))):s=600x600" \
            -frames:v 1 "$root/cover-$k.jpg"
        ffmpeg -v error -y -i "$audio" -i "$root/cover-$k.jpg" -map 0:a -map 1:v -c copy \
            -disposition:v attached_pic "$root/source-$k.$ext"
    done
    for ((i = 0; i < n; i++)); do
        d="$music/folder $((i % 60))"
        mkdir -p "$d"
        src="$root/source.$ext"
        ((covers > 0)) && src="$root/source-$((i % covers)).$ext"
        ln "$src" "$d/Artist $((i % 37)) - Title $i.$ext"
    done
    echo "$stamp" >"$music/.stamp"
fi

# 只扫合成的目录; 不显示桌面歌词浮层, 免得它的帧混进来
printf '{"version": 1, "musicDirs": ["%s"]}\n' "$music" >"$XDG_CONFIG_HOME/$app/player.json"
printf '{"version": 1, "shown": false}\n' >"$XDG_CONFIG_HOME/$app/config.json"
[[ -n ${HXS_PERF_WRITE_JSON:-} ]] && cp "$HXS_PERF_WRITE_JSON" "$XDG_CONFIG_HOME/$app/write.json"

# 无头合成器: 窗口不上用户的屏幕; 退出时关掉
if [[ -z ${HXS_PERF_DISPLAY:-} ]]; then
    HXS_PERF_DISPLAY=hxs-perf-$$
    env -u WAYLAND_DISPLAY -u DISPLAY kwin_wayland --virtual --no-lockscreen --socket "$HXS_PERF_DISPLAY" \
        --width 1600 --height 1000 >"$root/kwin.log" 2>&1 </dev/null &
    kwin=$!
    trap 'kill $kwin 2>/dev/null' EXIT
    for _ in $(seq 50); do
        [[ -S ${XDG_RUNTIME_DIR:?}/$HXS_PERF_DISPLAY ]] && break
        sleep 0.1
    done
fi
export WAYLAND_DISPLAY=$HXS_PERF_DISPLAY QT_QPA_PLATFORM=wayland

log=$root/perf-$(date +%H%M%S).log
: >"$log"
# USER 换掉后单实例套接字 (hxloli-studio-$USER) 不会把命令交给正在跑的那份
USER=hxsperf HXDL_PERF_LOG=$log HXDL_PERF_SCRIPT=1 timeout 180 "$bin" --no-tray --port 47999 >"$root/stderr.log" 2>&1 || {
    echo "exit $? (stderr: $root/stderr.log)" >&2
}
grep -E '\[library\]' "$root/stderr.log" || true
echo "--- $log"
cat "$log"
