cmake_minimum_required(VERSION 3.16)
project(qlgl_installed_kit LANGUAGES C)

# 这个工程**不在 qlgl 源码树里构建**：它假设 qlgl 已经装到某个 prefix。
#
#   cmake -S example/52_installed_kit -B build52 \
#         -DCMAKE_PREFIX_PATH=/usr/local
#   cmake --build build52 -j6
find_package(qlgl REQUIRED)

if(NOT TARGET qlgl::qlkit)
    message(FATAL_ERROR
        "找不到 qlgl::qlkit；安装 qlgl 时请保持 QLGL_BUILD_WIDGETS=ON")
endif()

# 安装后的 qlglConfig.cmake 会把 ql_widget_package() 一起带进来。
# 这里放一个最小的模板型第三方包，验证“外部工程也能生成 manifest”。
ql_widget_package(qlx_demo_pill
    MANIFESTS ${CMAKE_CURRENT_SOURCE_DIR}/packages/pill/manifest.json)

# WIN32：Windows 上走 GUI 子系统，启动时不会多一个 cmd 黑窗。
add_executable(installed_kit WIN32 main.c)
target_link_libraries(installed_kit PRIVATE qlgl::qlkit qlx_demo_pill)
target_include_directories(installed_kit PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/pill)
target_compile_definitions(installed_kit PRIVATE
    QL_EX_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    _POSIX_C_SOURCE=200809L)
