# 用法：cmake -DSALIDA=<shaders.h> "-DBINARIOS=<a.spv;b.spv...>" -P incrustar.cmake
# 把每个二进制写成字节数组，名字取文件名并转大写
# （vs_sprite.spv -> SHADER_VS_SPRITE）。
set(texto "// 由 cmake/incrustar.cmake 从 src/render/shaders/*.hlsl 生成。请勿编辑。\n#pragma once\n\n")
foreach(b IN LISTS BINARIOS)
    get_filename_component(nombre ${b} NAME_WE)
    string(TOUPPER ${nombre} nombre)
    file(READ ${b} hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
    string(APPEND texto "inline constexpr unsigned char SHADER_${nombre}[] = {${bytes}};\n")
endforeach()
file(WRITE ${SALIDA} "${texto}")
