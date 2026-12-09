# 仅 Windows（在 CMakeLists.txt 的 if(WIN32) 里被包含）：src/render/shaders/*.hlsl 的 HLSL 源码用 dxc.exe
# （Windows SDK，随 Visual Studio 安装；会给 DXIL 签名）编译成 DXIL，再嵌入到
# ${CMAKE_BINARY_DIR}/generado/shaders.h，成为 SHADER_<入口> 字节数组；当 SDL_GetGPUShaderFormats()
# 报告 SDL_GPU_SHADERFORMAT_DXIL 时，Gpu::crear_pipeline 就用这些数组。
# Linux/Vulkan 用 GLSL 对应版本（*.vert/*.frag -> 由 herramientas/compilar_shaders.sh 编成 SPIR-V），macOS/Metal 用
# 手写在 gpu.cpp 和 shaders_msl_anime4k.h 里的 MSL。改一处着色器要在三处同步；见 docs/fork/README.md。
# 每个输出一个入口点；若同一文件里各入口在同一寄存器绑定了不同纹理，则拆成多个文件
# （texto / texto_comp，anime4k_c1..c4 / d2s / resample）。

set(LIN_SHADERS_FUENTE ${CMAKE_SOURCE_DIR}/src/render/shaders)
# 文件:入口:阶段
set(LIN_SHADERS
    sprite:vs_sprite:vert sprite:fs_sprite:frag
    texto:fs_texto:frag texto_comp:fs_texto_comp:frag
    brillo:vs_brillo:vert brillo:fs_brillo:frag
    mundo:vs_mundo:vert mundo:fs_mundo:frag
    escalado:fs_escalado_xbr:frag escalado:fs_escalado_fsr:frag escalado:fs_escalado_crt:frag
    anime4k_c1:fs_anime4k_c1:frag anime4k_c2:fs_anime4k_c2:frag anime4k_c3:fs_anime4k_c3:frag
    anime4k_c4:fs_anime4k_c4:frag anime4k_d2s:fs_anime4k_d2s:frag anime4k_resample:fs_anime4k_resample:frag)

set(LIN_SHADERS_DIR ${CMAKE_BINARY_DIR}/generado)
set(LIN_SHADERS_H ${LIN_SHADERS_DIR}/shaders.h)
file(MAKE_DIRECTORY ${LIN_SHADERS_DIR})

# 在开发者命令行下，WindowsSdkVerBinPath 指向 ...\Windows Kits\10\bin\<版本>\。
find_program(LIN_DXC dxc
    HINTS "$ENV{WindowsSdkVerBinPath}/x64" "$ENV{WindowsSdkVerBinPath}/arm64"
    DOC "dxc.exe from the Windows SDK (DXIL)")
if(NOT LIN_DXC)
    message(FATAL_ERROR "dxc.exe (Windows SDK) not found. Build from the Visual Studio developer console, "
                        "or pass -DLIN_DXC=<path to dxc.exe>.")
endif()
set(LIN_SHADERS_EXT dxil)

set(LIN_SHADERS_BINARIOS "")
foreach(s IN LISTS LIN_SHADERS)
    string(REPLACE ":" ";" partes ${s})
    list(GET partes 0 archivo)
    list(GET partes 1 entrada)
    list(GET partes 2 etapa)
    set(salida ${LIN_SHADERS_DIR}/${entrada}.${LIN_SHADERS_EXT})
    if(etapa STREQUAL vert)
        set(perfil vs_6_0)
    else()
        set(perfil ps_6_0)
    endif()
    set(comando ${LIN_DXC} -nologo -T ${perfil} -E ${entrada} -O3 -Fo ${salida} ${LIN_SHADERS_FUENTE}/${archivo}.hlsl)
    add_custom_command(OUTPUT ${salida} COMMAND ${comando}
        DEPENDS ${LIN_SHADERS_FUENTE}/${archivo}.hlsl
        COMMENT "Shader ${entrada} (${LIN_SHADERS_EXT})" VERBATIM)
    list(APPEND LIN_SHADERS_BINARIOS ${salida})
endforeach()

add_custom_command(OUTPUT ${LIN_SHADERS_H}
    COMMAND ${CMAKE_COMMAND} -DSALIDA=${LIN_SHADERS_H} "-DBINARIOS=${LIN_SHADERS_BINARIOS}"
            -P ${CMAKE_SOURCE_DIR}/cmake/incrustar.cmake
    DEPENDS ${LIN_SHADERS_BINARIOS} ${CMAKE_SOURCE_DIR}/cmake/incrustar.cmake
    COMMENT "Incrustando los shaders en shaders.h" VERBATIM)
