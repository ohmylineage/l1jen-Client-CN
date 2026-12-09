# 依赖用 FetchContent 就地拉取，并锁定到确切版本。
# 除了编译器和 CMake 之外不需要预装任何东西。
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# SDL3：窗口、输入、音频、GPU（macOS 用 Metal，Linux 用 Vulkan，Windows 用 D3D12）
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)  # cmake --install 只安装客户端，不安装 SDL 库
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.18
    GIT_SHALLOW TRUE)

# stb：只用 stb_image（读取原版界面的 PNG）
FetchContent_Declare(stb_src
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 003501f6d7a8668ce8b6d875e34dd97ad0d5d5b5)

# doctest：测试框架
FetchContent_Declare(doctest_src
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.4.11
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR sin_cmake)  # 只用它的头文件；它的 CMakeLists 与 CMake 4 不兼容

# dr_libs：只用 dr_mp3（游戏音乐是 MP3，SDL3 不带解码器）。公有领域 / MIT-0。
FetchContent_Declare(dr_libs_src
    GIT_REPOSITORY https://github.com/mackron/dr_libs.git
    GIT_TAG d422edf14ec2b81ac40a7f22b5a7f64276b5fc34
    SOURCE_SUBDIR sin_cmake)

FetchContent_MakeAvailable(SDL3 stb_src doctest_src dr_libs_src)

# stb 没有自带 CMakeLists：作为纯头文件库暴露
add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE ${stb_src_SOURCE_DIR})

add_library(dr_mp3 INTERFACE)
target_include_directories(dr_mp3 SYSTEM INTERFACE ${dr_libs_src_SOURCE_DIR})

# doctest：只用头文件；配合 -fno-exceptions 打开它的无异常模式
add_library(doctest INTERFACE)
target_include_directories(doctest SYSTEM INTERFACE ${doctest_src_SOURCE_DIR})
# USE_STD_HEADERS：直接包含 <ostream> 而不是自行前置声明；MSVC 在 CHECK 里打印
# std::string_view 时需要它（macOS 的 libc++ 下 doctest 已自动这么做）。
target_compile_definitions(doctest INTERFACE DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS DOCTEST_CONFIG_USE_STD_HEADERS)
