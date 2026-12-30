#!/bin/bash
# 用 MPLAB SNAP 烧录 PIC18F27Q10 固件（读 ID → 烧录 → 再烧一次作 SNAP 复位 → 读回校验）
# 用法：./flash.sh <hex路径>；无参数或 -h 显示帮助
# 注意：板子须先经 Type-C 上电（SNAP 不供电）
set -uo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
EXAMPLE_HEX="$(ls -1 "$HERE"/firmware/aimika_bridge_v*.hex 2>/dev/null | grep -v '_app\.hex$' | sort -V | tail -n 1)"
[ -n "$EXAMPLE_HEX" ] && EXAMPLE_HEX="${EXAMPLE_HEX#$HERE/}"
DEFAULT_HINT="${EXAMPLE_HEX:-firmware/aimika_bridge_v<版本>.hex}"

usage() {
    cat <<EOF
用法: ./flash.sh <hex路径>

用 MPLAB SNAP 烧录 PIC18F27Q10 固件（读 ID → 烧录 → 再烧一次作 SNAP 复位 → 读回校验）
  <hex路径>   要烧录的 hex（相对或绝对路径，脚本自动转绝对路径）
  -h, --help  显示本帮助

示例:
  ./flash.sh ${DEFAULT_HINT}
  ./flash.sh /路径/to/其它.hex

注意: 板子须先经 Type-C 上电（SNAP 不供电）；器件 PIC18F27Q10，读 ID 应为 0x7100。
环境变量: IPE=/path/to/ipecmd.sh
EOF
}

if [ $# -eq 0 ]; then usage; exit 1; fi
case "$1" in -h|--help) usage; exit 0 ;; esac

HEX="$1"
[ -f "$HEX" ] || { echo "找不到 hex: $HEX" >&2; exit 1; }
HEX="$(cd "$(dirname "$HEX")" && pwd)/$(basename "$HEX")"

# 找 ipecmd.sh：优先用环境变量 IPE；否则自动取 MPLAB X 最新版本（升级后无需改脚本）
if [ -z "${IPE:-}" ]; then
    IPE=$(ls -1d /Applications/microchip/mplabx/v*/mplab_platform/mplab_ipe/ipecmd.sh 2>/dev/null | sort -V | tail -n 1)
fi
if [ -z "${IPE:-}" ] || [ ! -f "$IPE" ]; then
    echo "找不到 ipecmd.sh：请安装 MPLAB X IPE，或设置环境变量 IPE=/path/to/ipecmd.sh" >&2
    exit 1
fi
echo "IPE: $IPE"
echo "HEX: $HEX  md5 $(md5 -q "$HEX")"
echo "时间: $(date '+%Y-%m-%d %H:%M:%S')"

run() {  # $1 = 步骤名，其余 = ipecmd 参数
    local step="$1"; shift
    local out rc
    out=$("$IPE" -P18F27Q10 -TPSNAP "$@" 2>&1); rc=$?
    echo "== $step (rc=$rc) =="
    echo "$out" | grep -iE 'Device Id|Succeeded|Failed|Fail|Error|Verify|complete|not found' | grep -viE 'Retries|Vendor' | cut -c1-140 | head -8
    if echo "$out" | grep -qi 'Programmer not found'; then
        echo
        echo "未检测到 MPLAB SNAP 编程器：请检查 SNAP 的 USB 连接/驱动（拔插一次试试）后重试，后续步骤已跳过。" >&2
        exit 9
    fi
    if [ "$rc" -ne 0 ]; then
        echo
        echo "步骤「$step」失败 (rc=$rc)，已中止。" >&2
        exit "$rc"
    fi
}

run "1 读器件 ID"      -I
run "2 烧录"           -F"$HEX" -M -OL
run "3 SNAP 复位(再烧)" -F"$HEX" -M -OL
run "4 读回校验"       -F"$HEX" -YP -OL
echo "完成: $(date '+%H:%M:%S')"
