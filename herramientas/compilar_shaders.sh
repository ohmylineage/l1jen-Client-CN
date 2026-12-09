#!/usr/bin/env bash
# 把 src/render/shaders 里的 GLSL 着色器编译成 SPIR-V，并生成 src/render/shaders_spirv.h
# （内嵌字节）。需要 glslangValidator。改动 .vert/.frag 后要重新运行。
set -euo pipefail
raiz="$(cd "$(dirname "$0")/.." && pwd)"
dir="$raiz/src/render/shaders"
out="$raiz/src/render/shaders_spirv.h"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
{
  echo "// 由 herramientas/compilar_shaders.sh 从 src/render/shaders/ 生成。请勿编辑。"
  echo "#pragma once"
  echo "#include <cstddef>"
  echo "namespace lin::spirv {"
  for f in sprite.vert sprite.frag texto.frag texto_comp.frag brillo.vert brillo.frag mundo.vert mundo.frag escalado_xbr.frag escalado_fsr.frag escalado_crt.frag anime4k_c1.frag anime4k_c2.frag anime4k_c3.frag anime4k_c4.frag anime4k_d2s.frag anime4k_resample.frag; do
    nombre="${f/./_}"
    glslangValidator -V --target-env vulkan1.0 -o "$tmp/$f.spv" "$dir/$f" >/dev/null
    echo "alignas(4) inline constexpr unsigned char ${nombre}[] = {"
    od -An -v -tx1 "$tmp/$f.spv" | sed 's/ *\([0-9a-f][0-9a-f]\)/0x\1,/g'
    echo "};"
  done
  echo "}  // namespace lin::spirv"
} > "$out"
echo "已生成 $out"
