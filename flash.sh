#!/bin/bash
# aimika_bridge 固件烧录脚本（本机 macOS，MPLAB SNAP）
#   标准流程：读 ID → 烧录 → 再烧一次作 SNAP 复位 → 读回校验
# 用法：./flash.sh [hex绝对路径]
# 注意：-F 必须是绝对路径；板子须先经 Type-C 上电（SNAP 不供电）
set -uo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
IPE="${IPE:-/Applications/microchip/mplabx/v6.35.1/mplab_platform/mplab_ipe/ipecmd.sh}"
HEX="${1:-$ROOT/firmware/aimika_bridge_v1.0.0.hex}"

[ -f "$HEX" ] || { echo "找不到 hex: $HEX" >&2; exit 1; }
echo "HEX: $HEX  md5 $(md5 -q "$HEX")"
echo "时间: $(date '+%Y-%m-%d %H:%M:%S')"

run() {  # $1 = 步骤名，其余 = ipecmd 参数
    local step="$1"; shift
    local out rc
    out=$("$IPE" -P18F27Q10 -TPSNAP "$@" 2>&1); rc=$?
    echo "== $step (rc=$rc) =="
    echo "$out" | grep -iE 'Device Id|Succeeded|Failed|Fail|Error|Verify|complete|not found' | grep -viE 'Retries|Vendor' | cut -c1-140 | head -8
    return $rc
}

run "1 读器件 ID"      -I
run "2 烧录"           -F"$HEX" -M -OL
run "3 SNAP 复位(再烧)" -F"$HEX" -M -OL
run "4 读回校验"       -F"$HEX" -YP -OL
echo "完成: $(date '+%H:%M:%S')"
