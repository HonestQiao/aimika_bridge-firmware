#!/bin/bash
# 按统一规则编译可经 Type-C 串口烧录的应用固件
# 用法：./build_app.sh [源码目录|main.c] [输出hex路径] [优化级别，默认 -O0]
#   - 无参数：编译当前项目 src/main.c → firmware/aimika_bridge_v<FW_VERSION>_app.hex
#   - 传目录：自动查找该目录下的 main.c；没有则报错提醒
#   - 以 main.c 所在目录为编译基准（工作目录 + -I），保证 #include "xxx.h" 正常
#   - 输出默认：当前项目 firmware/aimika_bridge_v<FW_VERSION>_app.hex（版本取自 src/board.h）；
#              其它源码 <目录>/<目录名>_app.hex
# 环境变量：XC8=xc8-cc 路径；DFP=PIC18F-Q_DFP 的 xc8 目录（可选）
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
DEFAULT_SRC="$HERE/src"

FW_VERSION=""
if [ -f "$HERE/src/board.h" ]; then
    FW_VERSION="$(awk -v key="FW_VERSION" '$1=="#define" && $2==key { split($0, a, "\""); print a[2]; exit }' "$HERE/src/board.h")"
fi
VER_TAG="${FW_VERSION:-<版本>}"
DEFAULT_OUT="$HERE/firmware/aimika_bridge_v${VER_TAG}_app.hex"

usage() {
    cat <<EOF
用法: ./build_app.sh [源码目录|main.c] [输出hex路径] [优化级别，默认 -O0]

按统一规则编译可经 Type-C 串口烧录的应用固件
  -mcodeoffset=0x800 -mrom=0x0800-0x0FFF,0x1600-0x1FFFF
  无参数           编译当前项目（src/main.c）到 firmware/aimika_bridge_v${VER_TAG}_app.hex
  <源码目录>       自动查找其中的 main.c；没有则报错
  <main.c>         直接指定 main.c 路径
  [输出hex路径]    默认 当前项目 firmware/aimika_bridge_v${VER_TAG}_app.hex；其它源码为 <main.c 所在目录>/<源码目录名>_app.hex
  [优化级别]       默认 -O0
  -h, --help       显示本帮助

以 main.c 所在目录为编译基准（工作目录 + -I），保证 #include "xxx.h" 等相对引用正常。
默认输出名中的版本号取自 src/board.h 的 FW_VERSION。
环境变量: XC8=/path/to/xc8-cc DFP=/path/to/PIC18F-Q_DFP/1.31.492/xc8

示例:
  ./build_app.sh                                  # 编译当前项目 → firmware/aimika_bridge_v${VER_TAG}_app.hex
  ./build_app.sh src /tmp/fw_app.hex              # 指定源码目录与输出
  ./build_app.sh src /tmp/fw_app.hex -O2
EOF
}

case "${1:-}" in -h|--help) usage; exit 0 ;; esac

XC8="${XC8:-xc8-cc}"
DFP="${DFP:-}"

if [ $# -eq 0 ]; then
    SRC_IN="$DEFAULT_SRC"
    USE_DEFAULT_OUT=1
else
    SRC_IN="$1"
    USE_DEFAULT_OUT=0
fi

if [ -d "$SRC_IN" ]; then
    SRC_DIR="$(cd "$SRC_IN" && pwd)"
    MAIN="$SRC_DIR/main.c"
    if [ ! -f "$MAIN" ]; then
        echo "找不到 main.c：$SRC_DIR" >&2
        echo "请提供包含 main.c 的源码目录，或直接指定 main.c 的路径" >&2
        exit 1
    fi
elif [ -f "$SRC_IN" ]; then
    MAIN="$(cd "$(dirname "$SRC_IN")" && pwd)/$(basename "$SRC_IN")"
    SRC_DIR="$(dirname "$MAIN")"
else
    echo "源码路径不存在：$SRC_IN" >&2
    exit 1
fi

if [ "$USE_DEFAULT_OUT" = 1 ]; then
    if [ -z "$FW_VERSION" ]; then
        echo "无法从 src/board.h 解析 FW_VERSION，无法确定默认输出文件名" >&2
        exit 1
    fi
    OUT_IN="$DEFAULT_OUT"
elif [ $# -ge 2 ]; then
    OUT_IN="$2"
else
    SRC_NAME="$(basename "$SRC_DIR")"
    [ -n "$SRC_NAME" ] && [ "$SRC_NAME" != "/" ] || SRC_NAME="app"
    OUT_IN="$SRC_DIR/${SRC_NAME}_app.hex"
fi
case "$OUT_IN" in
    /*) OUT="$OUT_IN" ;;
    *)  OUT="$(pwd)/$OUT_IN" ;;
esac
OPT="${3:--O0}"

if ! command -v "$XC8" >/dev/null 2>&1 && [ ! -f "$XC8" ]; then
    echo "找不到 XC8 编译器：$XC8" >&2
    echo "请安装 MPLAB XC8 v4.00（含 PIC18F-Q_DFP 1.31.492），或设置 XC8=/path/to/xc8-cc" >&2
    exit 1
fi
# XC8 用相对路径指定时，转成绝对路径（编译时工作目录会切到源码目录）
if [ -f "$XC8" ] && [ "${XC8#/}" = "$XC8" ]; then
    XC8="$(cd "$(dirname "$XC8")" && pwd)/$(basename "$XC8")"
fi

# 解析器件支持包（DFP）：优先环境变量 DFP；否则自动查找本机 PIC18F-Q_DFP 最新版本
if [ -z "$DFP" ]; then
    for base in \
        "$HOME/.mchp_packs/Microchip/PIC18F-Q_DFP" \
        /Applications/microchip/mplabx/v*/packs/Microchip/PIC18F-Q_DFP \
        /Applications/microchip/xc8/v*/packs/Microchip/PIC18F-Q_DFP; do
        [ -d "$base" ] || continue
        latest="$(ls -1d "$base"/*/xc8 2>/dev/null | sort -V | tail -n 1)"
        if [ -n "$latest" ] && [ -d "$latest" ]; then
            DFP="$latest"
            break
        fi
    done
fi
if [ -z "$DFP" ] || [ ! -d "$DFP" ]; then
    echo "找不到 PIC18F-Q_DFP（器件支持包）：" >&2
    echo "请安装 PIC18F-Q_DFP，或设置环境变量 DFP=/path/to/PIC18F-Q_DFP/<版本>/xc8" >&2
    exit 1
fi
DFP_OPT=(-mdfp="$DFP")

# 在 main.c 所在目录编译，并显式加 -I，确保同目录及相对路径头文件可被找到
(
    cd "$SRC_DIR"
    "$XC8" -mcpu=18F27Q10 ${DFP_OPT[@]+"${DFP_OPT[@]}"} "$OPT" \
        -mcodeoffset=0x800 "-mrom=0x0800-0x0FFF,0x1600-0x1FFFF" \
        -I"$SRC_DIR" "$MAIN" -o "$OUT"
)

echo "生成: $OUT"
ls -l "$OUT"
