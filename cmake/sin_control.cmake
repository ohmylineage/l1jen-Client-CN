# 用法：cmake -DBIN=<可执行文件> -P sin_control.cmake
# 若可执行文件里含实时控制通道（socket 路径文本）就报错。
file(STRINGS "${BIN}" encontrado REGEX "lineage-control-" LIMIT_COUNT 1)
if(encontrado)
    message(FATAL_ERROR "${BIN} incluye el control en vivo (LIN_CONTROL): no puede ser una versión final")
endif()
