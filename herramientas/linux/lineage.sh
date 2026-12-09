#!/bin/sh
# `cmake --install` 放在 <prefix>/bin/lineage 的启动器：它调用 <prefix>/share/lineage-cliente/lineage，
# 后者会在自己旁边找 datos/（直接做符号链接在有些系统上不行）。
d=$(dirname "$0")
exec "$d/../share/lineage-cliente/lineage" "$@"
