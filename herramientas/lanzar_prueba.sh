#!/usr/bin/env bash
# 在不可见的虚拟屏幕上启动一个“测试”客户端实例（Xvfb + 软件 Vulkan lavapipe），
# 这样自动化测试永远不会弹出窗口、抢焦点或挡住用户的屏幕。
# 用法：herramientas/lanzar_prueba.sh <settings.ini> [日志文件]
# 打印客户端的 PID；它的实时控制 socket 是 /tmp/lineage-control-<pid>.sock。
# 停止方式：kill <pid>   （绝不要用 pkill：用户可能在另一个实例里玩）
set -euo pipefail
raiz="$(cd "$(dirname "$0")/.." && pwd)"
config="${1:?usage: lanzar_prueba.sh <settings.ini> [log]}"
log="${2:-/dev/null}"
export LIN_CONFIG="$config" LIN_NO_FOCUS=1
export SDL_VIDEODRIVER=x11 VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.json
# 软件渲染很吃 CPU：限制为 2 个线程并给最低优先级，机器仍可正常使用。
export LP_NUM_THREADS=2
setsid nice -n 19 xvfb-run -a -s "-screen 0 1280x1024x24" "$raiz/build/debug/lineage" > "$log" 2>&1 < /dev/null &
for _ in $(seq 50); do
    pid=$(pgrep -n -f "^$raiz/build/debug/lineage$" || true)
    [[ -n "$pid" && -S /tmp/lineage-control-$pid.sock ]] && { echo "$pid"; exit 0; }
    sleep 0.2
done
echo "lanzar_prueba：客户端没有启动（见 $log）" >&2
exit 1
