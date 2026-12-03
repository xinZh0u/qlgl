cmake_minimum_required(VERSION 3.16)

project(qlgl LANGUAGES C VERSION 0.1.0)

# **必须在 `add_library` / `target_include_directories` 之前**：那里的
# `$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>` 是**配置期字符串展开**，
# 若此时 `CMAKE_INSTALL_INCLUDEDIR` 还没定义，就展开成空串 → 导出的
# `qlglTargets.cmake` 里 `INTERFACE_INCLUDE_DIRECTORIES` 丢掉
# `${_IMPORT_PREFIX}/include`，消费方编译期报 "qlgl/qlgl.h: 没有那个文件"。
# 注意这个 bug **会自己藏起来**：`include(GNUInstallDirs)` 把值写进 CMakeCache，
# 所以同一个 build 目录再 configure 一次就"好了"，只有全新配置才复现。
include(GNUInstallDirs)

# 如果外部用 CFLAGS 打开了 sanitizer（build-san 就是这么配的），C++ 源
# （ThorVG）也要一起插桩，并且让 sanitizer 运行时出现在链接行的**前面**：
# 否则 libstdc++ 排在 libasan 之前，运行期会报
# "ASan runtime does not come first in initial library list"。
if(CMAKE_C_FLAGS MATCHES "-fsanitize=[^ ]+")
    string(REGEX MATCHALL "-fsanitize=[^ ]+" _ql_san_flags "${CMAKE_C_FLAGS}")
    foreach(_f ${_ql_san_flags})
        string(APPEND CMAKE_CXX_FLAGS " ${_f}")
        string(APPEND CMAKE_EXE_LINKER_FLAGS " ${_f}")
    endforeach()
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)          # 严格 -std=c11，防止误用 POSIX/编译器扩展

# 编译器告警旗标：MSVC 不认 -Wall/-Wextra，第三方源码也不能带 GCC 专用选项。
if(MSVC)
    set(QL_WARN_FLAGS /W4 /utf-8)
    set(QL_QUIET_FLAGS /w /utf-8)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    set(QL_WARN_FLAGS -Wall -Wextra)
    set(QL_QUIET_FLAGS -w)
endif()

# 给编辑器用的编译数据库（.vscode/c_cpp_properties.json / clangd 都读它）
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

file(GLOB_RECURSE QLGL_SRC CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c
)

add_library(qlgl STATIC ${QLGL_SRC})
# 导出后是 qlgl::qlgl；源码树内也提供同名 alias，让 ql_widget_package() 只有一条链接路径。
add_library(qlgl::qlgl ALIAS qlgl)

# GLOB 会收进所有平台的 port 文件；用 HEADER_FILE_ONLY 把不属于本平台的排除掉。
if(WIN32)
    set_source_files_properties(
        ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qldisp_x11.c
        ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qldisp_wayland.c
        ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qlgfx_gl.c
        PROPERTIES HEADER_FILE_ONLY TRUE)
else()
    set_source_files_properties(
        ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qldisp_win32.c
        ${CMAKE_CURRENT_SOURCE_DIR}/src/text/qlfont_dwrite.c
        PROPERTIES HEADER_FILE_ONLY TRUE)
endif()

target_include_directories(qlgl PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
# 守卫：这里展开为空串时，安装包会丢掉 `${_IMPORT_PREFIX}/include`，
# 消费方编译期才报 "qlgl/qlgl.h 找不到"（而本仓内部构建完全正常）。
if(NOT CMAKE_INSTALL_INCLUDEDIR)
    message(FATAL_ERROR "QLGL: CMAKE_INSTALL_INCLUDEDIR 为空 —— "
                        "include(GNUInstallDirs) 必须在本行之前")
endif()
target_compile_options(qlgl PRIVATE ${QL_WARN_FLAGS})
# libm 是自己用的（缓动曲线、SDF、颜色插值），不借 FreeType 的传递依赖 ——
# 之前关掉 FreeType 之后例程集体链接失败，就是这个"顺手用别人的 -lm"
if(NOT WIN32)
    find_library(QL_LIBM m)
    if(QL_LIBM)
        target_link_libraries(qlgl PUBLIC ${QL_LIBM})
    endif()
endif()

# ---- Widget manifest：构建期从 manifest.json 生成 C 表 ----
#
#   ql_widget_package(<target>
#       MANIFESTS <a.json> [<b.json> ...]
#       [SOURCES <包自己的 C 行为> ...])
#
# 生成的 <stem>_manifest.c/.h 放在当前 binary dir；manifest 里的 c_name
# 决定 C 符号名，文件名只决定输出/包含名。
find_package(Python3 COMPONENTS Interpreter QUIET)
set(QL_WIDGET_TOOL ${CMAKE_CURRENT_SOURCE_DIR}/tools/qlwidget/qlwidget.py)

# 安装后的消费方也 include 同一份实现（由 qlglConfig.cmake 转发）。
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/QLWidgetPackage.cmake)

# ---- 官方 Widget Kit（第一方 Widget 包，不是 core 的一部分） ----
option(QLGL_BUILD_WIDGETS "构建官方 Widget Kit（qlkit）" ON)
if(QLGL_BUILD_WIDGETS)
    ql_widget_package(qlkit
        MANIFESTS
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/button.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/switch.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/tabs.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/input.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/select.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/formfield.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/dialog.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/toast.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/accordion.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/stepper.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/pagination.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/table.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/menu.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/slider.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/checkbox.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/radio.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/textarea.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/iconbutton.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/list.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/progress.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/tooltip.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/card.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/badge.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/divider.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/spinner.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/tree.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/datepicker.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/popover.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/vlist.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/imageviewer.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/formview.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/timepicker.json
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/commandpalette.json
        SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit.c
                ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit_form.c
                ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit_overlay.c
                ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit_more.c
                ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit_data.c
                ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit_m1.c
                ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit_m2.c)
    target_include_directories(qlkit PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/widgets>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
    set(QL_KIT_API_HEADERS ${QL_WIDGET_API_HEADERS})
    message(STATUS "QLGL: 官方 Widget Kit（qlkit）已启用（manifest 由生成器产出）")
endif()

# 图像能力预设：full（全开）/ lean（砍 PNG 与平台后端）/ raw-only（只吃构建期 RAW）
set(QLGL_IMG_PRESET "full" CACHE STRING "图像能力预设：full / lean / raw-only")
set_property(CACHE QLGL_IMG_PRESET PROPERTY STRINGS full lean raw-only)
# 预设只给"默认值"；命令行 -DQL_FEAT_IMG_xxx=0/1 永远优先（单品覆盖）
set(_ql_preset_bmp 1)
set(_ql_preset_qoi 1)
set(_ql_preset_png 1)
set(_ql_preset_platform 1)
set(_ql_preset_gif 1)
if(QLGL_IMG_PRESET STREQUAL "raw-only")
    set(_ql_preset_bmp 0)
    set(_ql_preset_qoi 0)
    set(_ql_preset_png 0)
    set(_ql_preset_platform 0)
    set(_ql_preset_gif 0)          # raw-only 只吃构建期 RAW：GIF 也不该编进来
elseif(QLGL_IMG_PRESET STREQUAL "lean")
    set(_ql_preset_png 0)
    set(_ql_preset_platform 0)
    set(_ql_preset_gif 0)
endif()
if(NOT DEFINED QL_FEAT_IMG_BMP)
    set(QL_FEAT_IMG_BMP ${_ql_preset_bmp})
endif()
if(NOT DEFINED QL_FEAT_IMG_QOI)
    set(QL_FEAT_IMG_QOI ${_ql_preset_qoi})
endif()
if(NOT DEFINED QL_FEAT_IMG_PNG)
    set(QL_FEAT_IMG_PNG ${_ql_preset_png})
endif()
if(NOT DEFINED QL_FEAT_IMG_PLATFORM)
    set(QL_FEAT_IMG_PLATFORM ${_ql_preset_platform})
endif()
if(NOT DEFINED QL_FEAT_IMG_GIF)
    set(QL_FEAT_IMG_GIF ${_ql_preset_gif})
endif()
# 一项一个宏。两处都用这份列表：`add_compile_definitions` 给本仓所有目标，
# `target_compile_definitions(PUBLIC)` 让消费方（find_package）也能看到 ——
# 后者的值最终会被写进 `qlgl.pc` 的 `Cflags`（见文件末尾），两条消费路径同源。
set(QL_IMG_DEFS
    QL_FEAT_IMG_BMP=${QL_FEAT_IMG_BMP}
    QL_FEAT_IMG_QOI=${QL_FEAT_IMG_QOI}
    QL_FEAT_IMG_PNG=${QL_FEAT_IMG_PNG}
    QL_FEAT_IMG_GIF=${QL_FEAT_IMG_GIF}
    QL_FEAT_IMG_PLATFORM=${QL_FEAT_IMG_PLATFORM})
add_compile_definitions(${QL_IMG_DEFS})
target_compile_definitions(qlgl PUBLIC ${QL_IMG_DEFS})

# 运行期建删/插入（P2）。桌面默认开；MCU 裸机构建不走 CMake，头文件默认 0。
option(QLGL_DYNAMIC_TREE "运行期建删/插入节点（桌面档）" ON)
set(QLGL_DYNAMIC_NODE_MAX 128 CACHE STRING
    "每棵界面预留给运行期 create 的节点槽位（QL_CFG_UI_DYNAMIC_NODE_MAX）")
if(QLGL_DYNAMIC_TREE)
    target_compile_definitions(qlgl PUBLIC
        QL_FEAT_UI_DYNAMIC_TREE=1
        QL_CFG_UI_DYNAMIC_NODE_MAX=${QLGL_DYNAMIC_NODE_MAX})
    message(STATUS "QLGL: 运行期建删已启用（预留 ${QLGL_DYNAMIC_NODE_MAX} 个节点）")
else()
    target_compile_definitions(qlgl PUBLIC QL_FEAT_UI_DYNAMIC_TREE=0)
endif()

option(QLGL_BUILD_TESTS "构建 test/ 下的示例与单元测试" ON)
option(QLGL_BUILD_EXAMPLES "构建 example/ 下的基本例程" ON)
option(QLGL_BUILD_BENCHMARK "构建 benchmark/ 下的可视化性能基准（bench_cpu / bench_gl）" ON)
# 运行期 HTML/CSS 解析器（M3.5 第 3 步）。MCU 侧关掉它即零字节成本
option(QLGL_BUILD_TEXT_PARSER "构建 ql_ui_load_text()（运行期 HTML/CSS 解析）" ON)
# 关掉解析器时 qlui_parse.c 不参与编译，而 tests/examples/benchmark 都直接调
# ql_ui_load_text()/ql_ui_load_html()。与其在链接期报一堆 undefined reference，
# 不如在配置期就说清楚。
if(NOT QLGL_BUILD_TEXT_PARSER AND (QLGL_BUILD_TESTS OR QLGL_BUILD_EXAMPLES OR QLGL_BUILD_BENCHMARK))
    message(FATAL_ERROR "QLGL_BUILD_TEXT_PARSER=OFF 时不能同时构建 tests/examples/benchmark；"
                        "请同时加 -DQLGL_BUILD_TESTS=OFF -DQLGL_BUILD_EXAMPLES=OFF -DQLGL_BUILD_BENCHMARK=OFF")
endif()
option(QLGL_BUILD_FREETYPE "构建 FreeType 矢量字体后端（中文/任意字号）" ON)
option(QLGL_BUILD_JPEG "构建 libjpeg-turbo 平台后端（JPEG；找不到就跳过）" ON)

# ---- libjpeg-turbo：平台后端的参考实现（JPEG）----
# 平台后端**接口**永远在（几十字节），这里加的是"自带一个 libjpeg 实现"。
if(QLGL_BUILD_TESTS OR QLGL_BUILD_EXAMPLES)
    set(_ql_need_jpeg_hint ON)
endif()
if(QLGL_BUILD_JPEG AND QL_FEAT_IMG_PLATFORM)
    find_package(JPEG QUIET)
    if(JPEG_FOUND)
        target_sources(qlgl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qlimage_jpeg.c)
        target_include_directories(qlgl PUBLIC ${JPEG_INCLUDE_DIRS})
        target_compile_definitions(qlgl PUBLIC QL_FEAT_IMG_LIBJPEG=1)
        target_link_libraries(qlgl PUBLIC ${JPEG_LIBRARIES})
        message(STATUS "QLGL: libjpeg-turbo 平台后端已启用（JPEG）")
    else()
        target_compile_definitions(qlgl PUBLIC QL_FEAT_IMG_LIBJPEG=0)
        message(STATUS "QLGL: 未找到 libjpeg，JPEG 只能靠外部注册的后端")
    endif()
else()
    target_compile_definitions(qlgl PUBLIC QL_FEAT_IMG_LIBJPEG=0)
endif()

# 没有 libjpeg 头时 qlimage_jpeg.c 连 #include 都过不了。
if(NOT (QLGL_BUILD_JPEG AND QL_FEAT_IMG_PLATFORM AND JPEG_FOUND))
    set_source_files_properties(
        ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qlimage_jpeg.c
        PROPERTIES HEADER_FILE_ONLY TRUE)
endif()

# ---- SVG：运行期矢量解码（默认 ThorVG；PlutoSVG 作为备选）----
# 默认只编 ThorVG（C++）；PlutoSVG 是纯 C 备用后端，-DQLGL_BUILD_SVG=ON 才编。
# `clip-path: path()` 复用 PlutoVG，可用 -DQLGL_BUILD_CLIP_PATH=OFF 裁掉。
set(_ql_third ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
set(_ql_plutovg_sources
    ${_ql_third}/plutovg/source/plutovg-blend.c
    ${_ql_third}/plutovg/source/plutovg-canvas.c
    ${_ql_third}/plutovg/source/plutovg-font.c
    ${_ql_third}/plutovg/source/plutovg-matrix.c
    ${_ql_third}/plutovg/source/plutovg-paint.c
    ${_ql_third}/plutovg/source/plutovg-path.c
    ${_ql_third}/plutovg/source/plutovg-rasterize.c
    ${_ql_third}/plutovg/source/plutovg-surface.c
    ${_ql_third}/plutovg/source/plutovg-ft-math.c
    ${_ql_third}/plutovg/source/plutovg-ft-raster.c
    ${_ql_third}/plutovg/source/plutovg-ft-stroker.c)
set(_ql_plutosvg_sources ${_ql_third}/plutosvg/source/plutosvg.c)
# qlsvg 构建期工具固定用 PlutoSVG（与目标机后端无关）
set(_ql_svg_sources ${_ql_plutovg_sources} ${_ql_plutosvg_sources})

target_include_directories(qlgl PRIVATE
    ${_ql_third}/plutovg/include
    ${_ql_third}/plutovg/source
    ${_ql_third}/plutosvg/source)

# raw-only 预设/交叉编译：默认不把 SVG 后端链进来
if(QLGL_IMG_PRESET STREQUAL "raw-only" OR CMAKE_CROSSCOMPILING)
    set(_ql_svg_default OFF)
else()
    set(_ql_svg_default ON)
endif()
option(QLGL_BUILD_THORVG "默认 SVG 后端（ThorVG，C++；全量 loader）" ${_ql_svg_default})
option(QLGL_BUILD_SVG "备用 SVG 后端（PlutoSVG，纯 C）" OFF)
option(QLGL_BUILD_CLIP_PATH "clip-path: path()（复用 PlutoVG 路径解析）" ${_ql_svg_default})

# PlutoVG：默认只为 clip-path 编译；开 QLGL_BUILD_SVG 时同时供备用后端使用
if(QLGL_BUILD_SVG OR QLGL_BUILD_CLIP_PATH)
    target_sources(qlgl PRIVATE ${_ql_plutovg_sources})
    set_source_files_properties(${_ql_plutovg_sources} PROPERTIES COMPILE_OPTIONS "${QL_QUIET_FLAGS}")
    target_compile_definitions(qlgl PRIVATE
        PLUTOVG_BUILD_STATIC=1
        PLUTOVG_DISABLE_FONT_FACE_CACHE_LOAD=1
        PLUTOVG_DISABLE_IMAGE_WRITE=1)
    target_compile_definitions(qlgl PUBLIC QL_FEAT_CSS_CLIP_PATH_FILE=1)
else()
    target_compile_definitions(qlgl PUBLIC QL_FEAT_CSS_CLIP_PATH_FILE=0)
endif()

if(QLGL_BUILD_SVG)
    target_sources(qlgl PRIVATE ${_ql_plutosvg_sources})
    set_source_files_properties(${_ql_plutosvg_sources} PROPERTIES COMPILE_OPTIONS "${QL_QUIET_FLAGS}")
    target_compile_definitions(qlgl PRIVATE PLUTOSVG_BUILD_STATIC=1)
    target_compile_definitions(qlgl PUBLIC QL_FEAT_IMG_SVG_PLUTOSVG=1)
    message(STATUS "QLGL: SVG 备用后端 PlutoSVG 已启用")
else()
    target_compile_definitions(qlgl PUBLIC QL_FEAT_IMG_SVG_PLUTOSVG=0)
endif()

# ---- SVG 后端：ThorVG（默认，C++）----
# CPU 引擎 + 全量 loader（SVG/Lottie/PNG/JPEG/WebP/GIF/SFNT/media）+ C API。
# 与 PlutoSVG 共用 src/draw/qlimage_svg.c 的预检查/尺寸/输出转换。
if(QLGL_BUILD_THORVG)
    if(NOT CMAKE_CXX_COMPILER_LOADED)
        enable_language(CXX)
    endif()
    find_package(Threads REQUIRED)

    set(_ql_tvg ${_ql_third}/thorvg)
    # 完整 loader 集合：SVG / Lottie / PNG / JPG / WebP / GIF / SFNT(ttf,otf) / media。
    # 第三方解码器用 ThorVG 自带的 static 版本（lodepng / jpgd / libwebp），
    # 不依赖系统库；lottie 的 JS expressions（jerryscript）不编。
    file(GLOB _ql_tvg_sources CONFIGURE_DEPENDS
        ${_ql_tvg}/src/common/*.cpp
        ${_ql_tvg}/src/renderer/*.cpp
        ${_ql_tvg}/src/renderer/cpu_engine/*.cpp
        ${_ql_tvg}/src/modules/raw/*.cpp
        ${_ql_tvg}/src/modules/svg/*.cpp
        ${_ql_tvg}/src/modules/png/static/*.cpp
        ${_ql_tvg}/src/modules/jpg/static/*.cpp
        ${_ql_tvg}/src/modules/gif/load/*.cpp
        ${_ql_tvg}/src/modules/gif/save/*.cpp
        ${_ql_tvg}/src/modules/sfnt/*.cpp
        ${_ql_tvg}/src/modules/lottie/*.cpp
        ${_ql_tvg}/src/modules/media/*.cpp
        ${_ql_tvg}/src/bindings/capi/*.cpp)
    file(GLOB_RECURSE _ql_tvg_webp CONFIGURE_DEPENDS
        ${_ql_tvg}/src/modules/webp/static/*.cpp)
    list(APPEND _ql_tvg_sources ${_ql_tvg_webp})

    set(_ql_tvg_cfg ${CMAKE_CURRENT_BINARY_DIR}/third_party/thorvg)
    file(MAKE_DIRECTORY ${_ql_tvg_cfg})
    file(WRITE ${_ql_tvg_cfg}/config.h
        "#define THORVG_VERSION_STRING \"1.2.0\"\n"
        "#define THORVG_CPU_ENGINE_SUPPORT 1\n"
        "#define THORVG_SVG_LOADER_SUPPORT 1\n"
        "#define THORVG_PNG_LOADER_SUPPORT 1\n"
        "#define THORVG_JPG_LOADER_SUPPORT 1\n"
        "#define THORVG_GIF_LOADER_SUPPORT 1\n"
        "#define THORVG_WEBP_LOADER_SUPPORT 1\n"
        "#define THORVG_LOTTIE_LOADER_SUPPORT 1\n"
        "#define THORVG_SFNT_LOADER_SUPPORT 1\n"
        "#define THORVG_TTF_LOADER_SUPPORT 1\n"
        "#define THORVG_OTF_LOADER_SUPPORT 1\n"
        "#define THORVG_MEDIA_LOADER_SUPPORT 1\n"
        "#define THORVG_GIF_SAVER_SUPPORT 1\n"
        "#define THORVG_FILE_IO_SUPPORT 1\n"
        "#define THORVG_CAPI_BINDING_SUPPORT 1\n")

    target_sources(qlgl PRIVATE ${_ql_tvg_sources}
        ${CMAKE_CURRENT_SOURCE_DIR}/src/draw/qlimage_svg_thorvg.cpp)
    target_include_directories(qlgl PRIVATE
        ${_ql_tvg}/inc
        ${_ql_tvg}/src
        ${_ql_tvg}/src/common
        ${_ql_tvg}/src/renderer
        ${_ql_tvg}/src/renderer/cpu_engine
        ${_ql_tvg}/src/modules
        ${_ql_tvg}/src/modules/svg
        ${_ql_tvg}/src/modules/raw
        ${_ql_tvg}/src/modules/png/static
        ${_ql_tvg}/src/modules/jpg/static
        ${_ql_tvg}/src/modules/webp/static
        ${_ql_tvg}/src/modules/gif/load
        ${_ql_tvg}/src/modules/gif/save
        ${_ql_tvg}/src/modules/sfnt
        ${_ql_tvg}/src/modules/lottie
        ${_ql_tvg}/src/modules/media
        ${_ql_tvg}/src/bindings/capi
        ${_ql_tvg_cfg})
    target_compile_definitions(qlgl PRIVATE TVG_STATIC=1)
    target_compile_definitions(qlgl PUBLIC QL_FEAT_IMG_SVG_THORVG=1)
    # 第三方 C++ 代码：不刷我们的告警；ThorVG 本身支持关异常/RTTI
    if(MSVC)
        set(_ql_tvg_cxx_opts /w /utf-8)
    else()
        set(_ql_tvg_cxx_opts "-w;-fno-exceptions;-fno-rtti")
    endif()
    set_source_files_properties(${_ql_tvg_sources}
        ${CMAKE_CURRENT_SOURCE_DIR}/src/draw/qlimage_svg_thorvg.cpp
        PROPERTIES
        CXX_STANDARD 14
        CXX_STANDARD_REQUIRED ON
        COMPILE_OPTIONS "${_ql_tvg_cxx_opts}")
    target_link_libraries(qlgl PRIVATE Threads::Threads)
    # C 消费方（cc 链接静态库）不会自动带 C++ 运行时；显式挂到接口上。
    if(NOT MSVC)
        if(APPLE)
            target_link_libraries(qlgl PUBLIC c++)
        else()
            target_link_libraries(qlgl PUBLIC stdc++)
        endif()
    endif()
    message(STATUS "QLGL: SVG 默认后端 ThorVG 已启用（CPU 引擎 + 全量 loader）")
else()
    target_compile_definitions(qlgl PUBLIC QL_FEAT_IMG_SVG_THORVG=0)
endif()

# 至少有一个后端才启用运行期 SVG；两个都没有时 `.svg` → UNSUPPORTED。
if(QLGL_BUILD_SVG OR QLGL_BUILD_THORVG)
    target_compile_definitions(qlgl PUBLIC QL_FEAT_IMG_SVG=1)
else()
    target_compile_definitions(qlgl PUBLIC QL_FEAT_IMG_SVG=0)
    message(STATUS "QLGL: 运行期 SVG 解码关闭（.svg → QL_ERR_UNSUPPORTED）")
endif()

# 宿主工具 qlsvg：构建期把 SVG 转成 PNG（MCU / 预渲染资源）。
# **独立于 QLGL_BUILD_SVG**：目标机裁掉 SVG 时，开发机仍然需要这个工具。
if(NOT CMAKE_CROSSCOMPILING)
    option(QLGL_BUILD_QLSVG "构建宿主工具 qlsvg（SVG → PNG）" ON)
else()
    set(QLGL_BUILD_QLSVG OFF)
endif()
if(QLGL_BUILD_QLSVG)
    add_executable(qlsvg ${CMAKE_CURRENT_SOURCE_DIR}/tools/qlsvg/qlsvg.c
                         ${_ql_svg_sources})
    set_source_files_properties(${_ql_svg_sources} PROPERTIES COMPILE_OPTIONS "${QL_QUIET_FLAGS}")
    target_include_directories(qlsvg PRIVATE
        ${_ql_third}/plutovg/include
        ${_ql_third}/plutovg/source
        ${_ql_third}/plutosvg/source)
    target_compile_definitions(qlsvg PRIVATE
        PLUTOVG_BUILD_STATIC=1
        PLUTOSVG_BUILD_STATIC=1)
    if(UNIX)
        target_link_libraries(qlsvg PRIVATE m)
    endif()
    message(STATUS "QLGL: 宿主工具 qlsvg 已启用（SVG → PNG）")
endif()

# SVG 资产兼容性自检：批量解码 + 静态特性扫描（要看运行期解码器，故依赖
# QLGL_BUILD_SVG）。输出 fail/block/warn 与不支持特性汇总，--strict 可当 CI 门槛。
if((QLGL_BUILD_SVG OR QLGL_BUILD_THORVG) AND NOT CMAKE_CROSSCOMPILING)
    add_executable(qlsvgprobe ${CMAKE_CURRENT_SOURCE_DIR}/tools/qlsvgprobe/qlsvgprobe.c)
    target_link_libraries(qlsvgprobe PRIVATE qlgl)
    message(STATUS "QLGL: 宿主工具 qlsvgprobe 已启用（SVG 资产自检）")
endif()

# ---- QLMedia：媒体播放引擎（M1：音频）----
# 核心总是编译（关掉时提供"明确不支持"的桩）；FFmpeg 找到才启用默认解码后端。
option(QLGL_BUILD_MEDIA "构建 QLMedia（<audio>/<video> 播放引擎，FFmpeg 音频后端）" ON)
target_sources(qlgl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/media/qlmedia.c)
find_package(Threads REQUIRED)
target_link_libraries(qlgl PUBLIC Threads::Threads)

set(QLGL_MEDIA_ENABLED 0)
if(QLGL_BUILD_MEDIA)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(FFMPEG QUIET IMPORTED_TARGET
                          libavformat libavcodec libavutil libswresample libswscale)
    endif()
    if(FFMPEG_FOUND)
        target_sources(qlgl PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src/media/qlmedia_ffmpeg.c
            ${CMAKE_CURRENT_SOURCE_DIR}/src/media/qlaudio_alsa.c)
        target_link_libraries(qlgl PUBLIC PkgConfig::FFMPEG ${CMAKE_DL_LIBS})
        target_compile_definitions(qlgl PUBLIC
            QL_FEAT_MEDIA=1 QL_FEAT_MEDIA_AUDIO=1
            QL_FEAT_MEDIA_FFMPEG=1 QL_FEAT_UI_MEDIA=1)
        set(QLGL_MEDIA_ENABLED 1)
        message(STATUS "QLGL: QLMedia 已启用（FFmpeg 音频 + ALSA dlopen）")
    else()
        message(STATUS "QLGL: 未找到 FFmpeg 开发库，QLMedia 关闭（<audio> 保持占位盒）")
    endif()
endif()
if(NOT QLGL_MEDIA_ENABLED)
    target_compile_definitions(qlgl PUBLIC
        QL_FEAT_MEDIA=0 QL_FEAT_MEDIA_FFMPEG=0 QL_FEAT_UI_MEDIA=0)
endif()

# ---- FreeType：矢量字体后端（PC/MPU；MCU 关掉即可，内置位图字体仍然可用） ----
if(QLGL_BUILD_FREETYPE)
    find_package(Freetype QUIET)
    if(FREETYPE_FOUND)
        target_sources(qlgl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/text/qlfont_ft.c)
        target_include_directories(qlgl PUBLIC ${FREETYPE_INCLUDE_DIRS})
        target_compile_definitions(qlgl PUBLIC QLGL_ENABLE_FREETYPE=1)
        target_link_libraries(qlgl PUBLIC ${FREETYPE_LIBRARIES})
        set(QLGL_FREETYPE_ENABLED 1)
        message(STATUS "QLGL: FreeType 矢量字体后端已启用")
    else()
        message(STATUS "QLGL: 未找到 FreeType，只用内置位图字体")
    endif()
endif()

# 文本栈（B8 的 @font-face / font-family 家族列表）**必须有 FreeType**：
# 没有它的构建要自动把它关掉，否则库自己就编不过（qlfont_ft.h 里的 #error 是给
# 直接 include 头文件的用户看的，不该被 CMake 造出来）。
if(NOT QLGL_FREETYPE_ENABLED)
    if(DEFINED QL_FEAT_CSS_FONT_STACK AND QL_FEAT_CSS_FONT_STACK)
        message(FATAL_ERROR
            "QL_FEAT_CSS_FONT_STACK=1 需要 FreeType：请打开 QLGL_BUILD_FREETYPE，"
            "或同时定义 -DQL_FEAT_CSS_FONT_STACK=0")
    endif()
    target_compile_definitions(qlgl PUBLIC QL_FEAT_CSS_FONT_STACK=0)
    message(STATUS "QLGL: 没有 FreeType → 文本栈（@font-face / 家族列表）已强制关闭")
endif()

# ---- B8 的第三方库：构建期探测 HarfBuzz / fribidi ----
#
# 两条路都能用（这是"平台选择第三方库"的落点）：
#   1. **有开发头文件** → 直连（`QLGL_HAVE_HARFBUZZ` / `QLGL_HAVE_FRIBIDI`），不依赖 dlopen；
#   2. **只有运行库**（很多发行版就是这样）→ 运行期 `dlopen("libharfbuzz.so.0")`；
#   3. 都没有 → 退回内建整形 / 内建 UAX#9 子集。
#
# 三种情况下**用户代码一行都不用改**。
option(QLGL_USE_HARFBUZZ "构建期直连 HarfBuzz（找不到头文件时自动退回运行期 dlopen）" ON)
option(QLGL_USE_FRIBIDI "构建期直连 fribidi（找不到头文件时自动退回运行期 dlopen）" ON)

if(QLGL_USE_HARFBUZZ)
    find_path(HARFBUZZ_INCLUDE_DIR hb.h PATH_SUFFIXES harfbuzz)
    find_library(HARFBUZZ_LIBRARY NAMES harfbuzz)
    if(HARFBUZZ_INCLUDE_DIR AND HARFBUZZ_LIBRARY)
        target_include_directories(qlgl PRIVATE ${HARFBUZZ_INCLUDE_DIR})
        target_link_libraries(qlgl PUBLIC ${HARFBUZZ_LIBRARY})
        target_compile_definitions(qlgl PUBLIC QLGL_HAVE_HARFBUZZ=1)
        message(STATUS "QLGL: HarfBuzz 直连（整形）")
    else()
        message(STATUS "QLGL: 未找到 HarfBuzz 开发头文件，整形将在运行期 dlopen（没有就退回内建）")
    endif()
endif()

if(QLGL_USE_FRIBIDI)
    find_path(FRIBIDI_INCLUDE_DIR fribidi/fribidi.h)
    find_library(FRIBIDI_LIBRARY NAMES fribidi)
    if(FRIBIDI_INCLUDE_DIR AND FRIBIDI_LIBRARY)
        target_include_directories(qlgl PRIVATE ${FRIBIDI_INCLUDE_DIR})
        target_link_libraries(qlgl PUBLIC ${FRIBIDI_LIBRARY})
        target_compile_definitions(qlgl PUBLIC QLGL_HAVE_FRIBIDI=1)
        message(STATUS "QLGL: fribidi 直连（双向）")
    else()
        message(STATUS "QLGL: 未找到 fribidi 开发头文件，双向将在运行期 dlopen（没有就退回内建）")
    endif()
endif()

# dlopen 本体（走的是 libdl；glibc 2.34+ 已经在 libc 里，链接空串也没事）
target_link_libraries(qlgl PUBLIC ${CMAKE_DL_LIBS})

if(UNIX AND NOT APPLE)
    find_package(X11)
endif()

# ---- HTML+CSS → C（相当于 Qt 的 uic）：把 test/web 下的页面编译成静态数据 ----
find_package(Python3 COMPONENTS Interpreter QUIET)

# 宿主工具 qltext：HTML/CSS → 静态 C 表 / .qlui。
# 它链的是库自己的解析器（src/ui/qlui_parse.c），所以 **语义只有一份**：
# 构建期、运行期、blob 三条路走的是同一段代码，不存在两份实现漂移。
if(QLGL_BUILD_TEXT_PARSER AND TARGET qlgl)
    add_executable(qltext ${CMAKE_CURRENT_SOURCE_DIR}/tools/qltext/qltext.c)
    target_link_libraries(qltext PRIVATE qlgl)
    message(STATUS "QLGL: 宿主工具 qltext 已启用（构建期 HTML/CSS 编译）")
endif()

# 宿主工具 qlperf：进程级 CPU/GPU/内存探针（调"拖动窗口掉帧"这类问题用）。
# 它不认识 qlgl 的任何类型 —— 只读 /proc 与 /sys，所以不算运行时依赖。
if(UNIX)
    add_executable(qlperf ${CMAKE_CURRENT_SOURCE_DIR}/tools/qlperf/qlperf.c)
    if(X11_FOUND)
        target_compile_definitions(qlperf PRIVATE HAVE_X11=1)
        if(TARGET X11::X11)
            target_link_libraries(qlperf PRIVATE X11::X11)
        else()
            target_include_directories(qlperf PRIVATE ${X11_INCLUDE_DIR})
            target_link_libraries(qlperf PRIVATE ${X11_LIBRARIES})
        endif()
    endif()
    message(STATUS "QLGL: 宿主工具 qlperf 已启用（CPU/GPU/内存探针）")
endif()

if(QLGL_BUILD_TESTS AND TARGET qltext)
    set(QL_UI_IN  ${CMAKE_CURRENT_SOURCE_DIR}/test/web)
    set(QL_UI_OUT ${CMAKE_CURRENT_BINARY_DIR}/ui)
    set(QL_UI_GEN ${QL_UI_OUT}/ui_demo.c ${QL_UI_OUT}/ui_demo.h
                  ${QL_UI_OUT}/ui_demo_blob.c)
    add_custom_command(
        OUTPUT ${QL_UI_GEN}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${QL_UI_OUT}
        COMMAND qltext cc
                --html ${QL_UI_IN}/ui_demo.html
                --css  ${QL_UI_IN}/ui_demo.css
                --out  ${QL_UI_OUT}
        DEPENDS ${QL_UI_IN}/ui_demo.html ${QL_UI_IN}/ui_demo.css qltext
        COMMENT "编译 HTML+CSS 为 C")
    add_custom_target(qlui ALL DEPENDS ${QL_UI_GEN})

    # ---- flex 布局用例：每个 html/css 组合编译成一个 doc ----
    set(QL_FLEX_CASES row grow justify align wrap column
                    posabs posfix posrel zidx ovf mixed frac paint dpr trans kf grad clip scale flip flipdemo showcase blur anim anim10 bench100 tags b4)
    set(QL_FLEX_GEN "")
    foreach(c ${QL_FLEX_CASES})
        set(_c  ${CMAKE_CURRENT_SOURCE_DIR}/test/web/flex/${c})
        set(_g  ${QL_UI_OUT}/ui_flex_${c}.c)
        add_custom_command(
            OUTPUT ${_g} ${QL_UI_OUT}/ui_flex_${c}.h
                   ${QL_UI_OUT}/ui_flex_${c}_blob.c
            COMMAND ${CMAKE_COMMAND} -E make_directory ${QL_UI_OUT}
            COMMAND qltext cc
                    --html ${_c}.html --css ${_c}.css
                    --name flex_${c} --out ${QL_UI_OUT}
            DEPENDS ${_c}.html ${_c}.css qltext
            COMMENT "编译 flex 用例 ${c}")
        list(APPEND QL_FLEX_GEN ${_g} ${QL_UI_OUT}/ui_flex_${c}.h
                                 ${QL_UI_OUT}/ui_flex_${c}_blob.c)
    endforeach()
    add_custom_target(qlui_flex ALL DEPENDS ${QL_FLEX_GEN})

    # ---- 构建期顺便产出 .qlui blob ----
    # 序列化只在 C 侧实现一次（src/ui/qlui_blob.c），因此这里链一个宿主工具，
    # 而不是让 Python 再实现一遍二进制格式（避免两份实现漂移）。
    if(TARGET qlgl)
        add_executable(qlblob
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/qlblob/qlblob.c
            ${QL_UI_GEN})
        add_dependencies(qlblob qlui)
        target_include_directories(qlblob PRIVATE ${QL_UI_OUT})
        target_link_libraries(qlblob PRIVATE qlgl)

        set(QL_UI_BLOB ${QL_UI_OUT}/ui_demo.qlui)
        add_custom_command(
            OUTPUT ${QL_UI_BLOB}
            COMMAND qlblob ${QL_UI_BLOB}
            DEPENDS qlblob ${QL_UI_GEN}
            COMMENT "生成 ui_demo.qlui")
        add_custom_target(qlui_blob ALL DEPENDS ${QL_UI_BLOB})
    endif()
endif()
if(NOT QLGL_BUILD_TEXT_PARSER)
    # 全库唯一吃外部文本的地方；不编它就没有任何运行期解析。
    # 注意：不能用 list(REMOVE_ITEM) —— qlgl 目标在 add_library 时已经把
    # QLGL_SRC 全量收进去了，改列表不会从已有目标里移除源文件。
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/ui/qlui_parse.c
        PROPERTIES HEADER_FILE_ONLY TRUE)
endif()

option(QLGL_BUILD_WAYLAND "构建 Linux Wayland 窗口后端" ON)
option(QLGL_BUILD_GL "构建 OpenGL ES 3.0 / EGL GPU 后端" ON)

set(_ql_wayland_backend_enabled OFF)
if(QLGL_BUILD_GL AND UNIX AND NOT APPLE)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(QL_EGL IMPORTED_TARGET egl)
        pkg_check_modules(QL_GLES IMPORTED_TARGET glesv2)
    endif()
    if(QL_EGL_FOUND AND QL_GLES_FOUND AND X11_FOUND)
        target_sources(qlgl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qlgfx_gl.c)
        target_compile_definitions(qlgl PUBLIC QLGL_ENABLE_GL=1)
        set(QLGL_ENABLE_GL_FLAG 1)
        target_link_libraries(qlgl PUBLIC PkgConfig::QL_EGL PkgConfig::QL_GLES)
        message(STATUS "QLGL: GL(ES3/EGL) GPU 后端已启用")
    else()
        message(STATUS "QLGL: 未找到 EGL/GLESv2，跳过 GPU 后端")
    endif()
endif()

if(QLGL_BUILD_WAYLAND AND UNIX AND NOT APPLE)
    find_package(PkgConfig QUIET)
    find_program(WAYLAND_SCANNER_EXECUTABLE NAMES wayland-scanner)
    if(PkgConfig_FOUND AND WAYLAND_SCANNER_EXECUTABLE)
        pkg_check_modules(WAYLAND_CLIENT IMPORTED_TARGET wayland-client)
        # GPU 后端要用 wl_egl_window（没有它就只能走 CPU 的 wl_shm）
        pkg_check_modules(WAYLAND_EGL IMPORTED_TARGET wayland-egl)
    endif()
    if(WAYLAND_CLIENT_FOUND AND WAYLAND_SCANNER_EXECUTABLE)
        set(QL_WL_PROTO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/port/protocols)
        set(QL_WL_GEN_DIR   ${CMAKE_CURRENT_BINARY_DIR}/wayland)
        set(QL_WL_HDR ${QL_WL_GEN_DIR}/xdg-shell-client-protocol.h)
        set(QL_WL_SRC ${QL_WL_GEN_DIR}/xdg-shell-protocol.c)
        add_custom_command(
            OUTPUT ${QL_WL_HDR} ${QL_WL_SRC}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${QL_WL_GEN_DIR}
            COMMAND ${WAYLAND_SCANNER_EXECUTABLE} client-header
                    ${QL_WL_PROTO_DIR}/xdg-shell.xml ${QL_WL_HDR}
            COMMAND ${WAYLAND_SCANNER_EXECUTABLE} private-code
                    ${QL_WL_PROTO_DIR}/xdg-shell.xml ${QL_WL_SRC}
            DEPENDS ${QL_WL_PROTO_DIR}/xdg-shell.xml
            COMMENT "生成 xdg-shell 协议代码")
        target_sources(qlgl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qldisp_wayland.c
                                    ${QL_WL_SRC})
        set(_ql_wayland_backend_enabled ON)
        target_include_directories(qlgl PUBLIC $<BUILD_INTERFACE:${QL_WL_GEN_DIR}>)
        target_compile_definitions(qlgl PUBLIC QLGL_ENABLE_WAYLAND=1)
        target_link_libraries(qlgl PUBLIC PkgConfig::WAYLAND_CLIENT)
        if(WAYLAND_EGL_FOUND)
            target_link_libraries(qlgl PUBLIC PkgConfig::WAYLAND_EGL)
            target_compile_definitions(qlgl PUBLIC QLGL_HAVE_WAYLAND_EGL=1)
        endif()
        message(STATUS "QLGL: Wayland 窗口后端已启用")
    else()
        message(STATUS "QLGL: 未找到 wayland-client / wayland-scanner，跳过 Wayland 后端")
    endif()
endif()
if(NOT _ql_wayland_backend_enabled)
    # GLOB_RECURSE 已先把该文件加入 qlgl；Wayland 关闭或依赖缺失时排除它，
    # 否则文件末尾的平台函数会在没有 Wayland 类型/头文件时继续编译。
    set_source_files_properties(
        ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qldisp_wayland.c
        PROPERTIES HEADER_FILE_ONLY TRUE)
endif()
option(QLGL_BUILD_X11 "构建 Linux X11 窗口后端" ON)

if(QLGL_BUILD_X11 AND UNIX AND NOT APPLE)
    if(X11_FOUND)
        target_sources(qlgl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qldisp_x11.c)
        target_compile_definitions(qlgl PUBLIC QLGL_ENABLE_X11=1)
        if(TARGET X11::X11)
            target_link_libraries(qlgl PUBLIC X11::X11)
        else()
            target_include_directories(qlgl PUBLIC ${X11_INCLUDE_DIR})
            target_link_libraries(qlgl PUBLIC ${X11_LIBRARIES})
        endif()
        # _NET_WM_SYNC_REQUEST（缩放时和窗口管理器对齐帧）要 XSync，位于 libXext
        if(X11_Xext_FOUND)
            target_compile_definitions(qlgl PRIVATE QLGL_HAVE_XSYNC=1)
            if(TARGET X11::Xext)
                target_link_libraries(qlgl PUBLIC X11::Xext)
            else()
                target_link_libraries(qlgl PUBLIC ${X11_Xext_LIB})
            endif()
        endif()
        message(STATUS "QLGL: X11 窗口后端已启用")
    else()
        message(STATUS "QLGL: 未找到 X11，跳过窗口后端")
    endif()
endif()

option(QLGL_BUILD_WIN32 "构建 Windows Win32 窗口后端（GDI）" ON)
if(WIN32 AND QLGL_BUILD_WIN32)
    target_sources(qlgl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/port/qldisp_win32.c)
    target_compile_definitions(qlgl PUBLIC QLGL_ENABLE_WIN32=1)
    target_link_libraries(qlgl PUBLIC user32 gdi32 imm32)
    message(STATUS "QLGL: Win32 窗口后端已启用（GDI / DIB）")
endif()

option(QLGL_BUILD_DWRITE "构建 Windows DirectWrite 字体后端（系统字体）" ON)
if(WIN32 AND QLGL_BUILD_DWRITE)
    target_sources(qlgl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/text/qlfont_dwrite.c)
    target_compile_definitions(qlgl PUBLIC QLGL_ENABLE_DWRITE=1)
    target_link_libraries(qlgl PUBLIC dwrite ole32)
    message(STATUS "QLGL: DirectWrite 字体后端已启用（Windows 系统字体）")
endif()

if(QLGL_BUILD_TESTS)
    enable_testing()

    # 模板型包（没有 C 行为）也走一遍生成 + 编译，避免只测 check 不测生成物
    if(QLGL_BUILD_WIDGETS)
        ql_widget_package(qlx_demo_badge
            MANIFESTS ${CMAKE_CURRENT_SOURCE_DIR}/test/widget/manifests/valid.json)
    endif()

    # manifest 生成器：合法样例 + 各类“明确失败”样例
    if(Python3_Interpreter_FOUND)
        add_test(NAME test_widget_manifest_ok
                 COMMAND ${Python3_EXECUTABLE} ${QL_WIDGET_TOOL} check
                         ${CMAKE_CURRENT_SOURCE_DIR}/test/widget/manifests/valid.json)
        foreach(_bad bad_type bad_abi bad_unknown_key bad_duplicate_event)
            add_test(NAME test_widget_manifest_${_bad}
                     COMMAND ${Python3_EXECUTABLE} ${QL_WIDGET_TOOL} check
                             ${CMAKE_CURRENT_SOURCE_DIR}/test/widget/manifests/${_bad}.json)
            set_tests_properties(test_widget_manifest_${_bad}
                                 PROPERTIES WILL_FAIL TRUE)
        endforeach()
    endif()
    file(GLOB QLGL_TEST_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test/*/*.c)
    foreach(test_src ${QLGL_TEST_SRC})
        get_filename_component(test_name ${test_src} NAME_WE)
        if(test_name STREQUAL "test_win32" AND NOT WIN32)
            continue()
        endif()
        # test/mcu 是裸机基准（arm-none-eabi + QEMU），不走主机的测试构建；
        # 它有自己的入口 test/mcu/build.sh。
        if(test_src MATCHES "/test/mcu/")
            continue()
        endif()
        if(test_name MATCHES "^test_web_ui$|^test_gl_vs_cpu$|^example_gl_window$|^example_bench_fps$|^test_ui_blob$|^example_ui_blob$|^test_flex$|^test_flex_auto$|^test_render$|^test_dpr$|^test_transition$|^test_keyframes$|^test_clip$|^test_scale$|^test_flip$|^test_blur$|^test_line_height$|^test_text_wrap$|^test_html_tags$|^test_text_style$|^test_scroll$|^test_input_edit$|^test_select$|^test_progress$|^test_details$|^test_dialog$|^test_image$|^test_golden$|^test_text_parse$|^test_text_reject$|^test_anim_stress$|^test_gl_dirty$|^test_pct_height$|^test_blur_dirty$|^test_caret_dirty$|^test_opacity$|^test_css_units$|^test_pseudo_text$|^test_transition_shorthand$|^test_text_adv$|^test_css_vars$|^test_media$|^test_calc$|^test_b4$|^test_b5$|^test_m8$|^test_grid$|^test_layer$|^test_transform$|^test_table$|^test_columns$|^test_font_stack$|^test_text_shape$|^test_b9$|^test_repeat$|^test_css_syntax$|^test_wayland$|^test_touch$|^example_anim_window$|^example_flip_window$|^example_showcase_window$|^example_bench_ui$")
            set(_ql_ui_sources ${QL_UI_GEN})
            add_executable(${test_name} ${test_src} ${_ql_ui_sources})
            add_dependencies(${test_name} qlui)
            target_include_directories(${test_name} PRIVATE ${QL_UI_OUT})
            if(test_name STREQUAL "test_text_parse")
                add_dependencies(${test_name} qlui_flex)
                target_compile_definitions(${test_name} PRIVATE
                    QL_TEXT_CASE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/test/web/flex")
            endif()
            if(test_name STREQUAL "test_golden")
                add_dependencies(${test_name} qlui_flex)
                target_compile_definitions(${test_name} PRIVATE
                    QL_GL_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/test/golden")
            endif()
            if(test_name STREQUAL "test_ui_blob")
                add_dependencies(${test_name} qlui_blob)
                target_compile_definitions(${test_name} PRIVATE
                    QL_UI_BLOB_PATH="${QL_UI_OUT}/ui_demo.qlui")
            endif()
            if(test_name STREQUAL "example_bench_ui")
                add_dependencies(${test_name} qlui_flex)
                target_sources(${test_name} PRIVATE ${QL_UI_OUT}/ui_flex_bench100.c)
            endif()
            if(test_name STREQUAL "test_flex" OR test_name STREQUAL "test_render" OR test_name STREQUAL "test_dpr" OR test_name STREQUAL "test_transition" OR test_name STREQUAL "test_keyframes" OR test_name STREQUAL "example_anim_window"
               OR test_name STREQUAL "test_gl_vs_cpu"
               OR test_name STREQUAL "test_gl_dirty"
               OR test_name STREQUAL "test_anim_stress"
               OR test_name STREQUAL "test_clip"
               OR test_name STREQUAL "test_scale"
               OR test_name STREQUAL "test_flip"
               OR test_name STREQUAL "test_blur"
               OR test_name STREQUAL "test_golden"
               OR test_name STREQUAL "test_text_parse"
               OR test_name STREQUAL "example_flip_window"
               OR test_name STREQUAL "example_showcase_window")
                add_dependencies(${test_name} qlui_flex)
                # 只要 doc 本体；_blob.c 会重复定义 qlui_blob_doc()
                foreach(c ${QL_FLEX_CASES})
                    target_sources(${test_name} PRIVATE ${QL_UI_OUT}/ui_flex_${c}.c)
                endforeach()
            endif()
            if(test_name STREQUAL "example_ui_blob")
                add_dependencies(${test_name} qlui_blob)
                target_compile_definitions(${test_name} PRIVATE
                    QL_UI_BLOB_DEFAULT="${QL_UI_OUT}/ui_demo.qlui")
            endif()
        else()
            add_executable(${test_name} ${test_src})
        endif()
        # 对拍语料目录：放在分支外面，因为它们不需要生成好的 doc
        if(test_name STREQUAL "test_png_assets" OR test_name STREQUAL "test_png_fuzz"
           OR test_name STREQUAL "test_image" OR test_name STREQUAL "test_image_backend")
            target_compile_definitions(${test_name} PRIVATE
                QL_PNG_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/test/assets/png")
        endif()
        if(test_name STREQUAL "test_gif_assets" OR test_name STREQUAL "test_jpeg")
            target_compile_definitions(${test_name} PRIVATE
                QL_IMG_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/test/assets/img")
        endif()
        if(test_name STREQUAL "test_image_svg_thorvg")
            target_compile_definitions(${test_name} PRIVATE
                QL_SVG_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/test/assets/svg")
        endif()
        target_link_libraries(${test_name} PRIVATE qlgl)
        if((test_name STREQUAL "test_kit" OR
            test_name STREQUAL "test_kit_golden" OR
            test_name STREQUAL "test_kit_dynamic" OR
            test_name STREQUAL "test_kit_m2") AND TARGET qlkit)
            target_link_libraries(${test_name} PRIVATE qlkit)
        endif()
        if(test_name STREQUAL "test_kit_golden")
            target_compile_definitions(${test_name} PRIVATE
                QL_KIT_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/test/golden/kit"
                QL_KIT_GALLERY_DIR="${CMAKE_CURRENT_SOURCE_DIR}/example/51_widget_gallery")
        endif()
        target_compile_options(${test_name} PRIVATE ${QL_WARN_FLAGS})
        # 窗口示例会进入事件循环，不能当单元测试跑
        if(NOT test_name MATCHES "^example_")
            add_test(NAME ${test_name} COMMAND ${test_name})
        endif()
    endforeach()

    # 生成器的错误路径（"明确失败"红线）现在由 test_text_reject 覆盖：
    # qlui.py 退化成宿主工具的壳之后，接受/拒绝集合只剩 C 侧那一份。

    # qltext blob（不经过编译器直接出 .qlui）必须与提交的基准逐字节相同。
    # 这条顺带证明"宿主工具 + 运行期"用的是同一段解析代码。
    set(QL_DIRECT_BLOB ${QL_UI_OUT}/direct_row.qlui)
    add_custom_command(
        OUTPUT ${QL_DIRECT_BLOB}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${QL_UI_OUT}
        COMMAND qltext blob --html ${QL_UI_IN}/flex/row.html
                --css ${QL_UI_IN}/flex/row.css --name flex_row --out ${QL_DIRECT_BLOB}
        DEPENDS qltext ${QL_UI_IN}/flex/row.html ${QL_UI_IN}/flex/row.css
        COMMENT "qltext blob 直接产出 .qlui")
    add_custom_target(qltext_blob ALL DEPENDS ${QL_DIRECT_BLOB})
    # `qltext check --platform` 的降级报告（退出码 3 = 有降级项）
    add_test(NAME test_qltext_platform
             COMMAND ${CMAKE_COMMAND}
                     -DQLTEXT=$<TARGET_FILE:qltext>
                     -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/test/assets
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/test/assets/platform_report.cmake)
    add_test(NAME test_qltext_blob
             COMMAND ${CMAKE_COMMAND} -E compare_files ${QL_DIRECT_BLOB}
                     ${CMAKE_CURRENT_SOURCE_DIR}/test/golden/row.qlui)

    # SVG 资产自检工具（运行期解码器）
    if(TARGET qlsvgprobe)
        if(QLGL_BUILD_SVG AND QLGL_BUILD_THORVG)
            set(_ql_have_both ON)
        else()
            set(_ql_have_both OFF)
        endif()
        add_test(NAME test_qlsvgprobe
                 COMMAND ${CMAKE_COMMAND}
                         -DQLSVGPROBE=$<TARGET_FILE:qlsvgprobe>
                         -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/test/assets
                         -DHAVE_BOTH=${_ql_have_both}
                         -DHAVE_PLUTO=${QLGL_BUILD_SVG}
                         -DHAVE_THORVG=${QLGL_BUILD_THORVG}
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/test/assets/probe_svg.cmake)
    endif()

    # 构建期 SVG 工具链（qlsvg → qltext）：MCU 的实际用法。
    # 没有 qlsvg（交叉编译/显式关掉）或没有 PNG 解码时跳过 —— 那是另一条合法预设。
    if(TARGET qlsvg AND QL_FEAT_IMG_PNG)
        add_test(NAME test_qlsvg
                 COMMAND ${CMAKE_COMMAND}
                         -DQLSVG=$<TARGET_FILE:qlsvg>
                         -DQLTEXT=$<TARGET_FILE:qltext>
                         -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/test/assets
                         -DBIN=${CMAKE_CURRENT_BINARY_DIR}
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/test/assets/gen_svg_tool.cmake)
    endif()

    # 命名约定（doc/命名与API风格.md）：typedef 形状的机械检查
    if(Python3_Interpreter_FOUND)
        add_test(NAME test_style
                 COMMAND ${Python3_EXECUTABLE}
                         ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_style.py)
    endif()

    # 安装/导出：装进临时 prefix，再用源码树外的示例消费 qlgl::qlkit 和
    # ql_widget_package()。不弹窗口；跨平台安装依赖不同，先在 Unix 档跑。
    if(TARGET qlkit AND Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING
       AND UNIX)
        add_test(NAME test_install_export
                 COMMAND ${CMAKE_COMMAND}
                         -DBUILD_DIR=${CMAKE_BINARY_DIR}
                         -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
                         -DINSTALL_DIR=${CMAKE_BINARY_DIR}/install-test/prefix
                         -DCONSUMER_BUILD=${CMAKE_BINARY_DIR}/install-test/consumer
                         -DCONFIG=$<CONFIG>
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/test/install/run.cmake)
        set_tests_properties(test_install_export PROPERTIES
                             TIMEOUT 300 LABELS install)
    endif()

    # 构建期转码（qltext cc --root）：生成物与基准逐字节比对。
    # 样例是 BMP，raw-only 预设把 BMP 解码器砍掉了 → 这条测不了，就不注册。
    if(NOT DEFINED QL_FEAT_IMG_BMP OR QL_FEAT_IMG_BMP)
        add_test(NAME test_qltext_assets
                 COMMAND ${CMAKE_COMMAND}
                         -DQLTEXT=$<TARGET_FILE:qltext>
                         -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/test/assets
                         -DBIN=${CMAKE_CURRENT_BINARY_DIR}
                         -DQL_FEAT_IMG_PLATFORM=${QL_FEAT_IMG_PLATFORM}
                         -DQL_FEAT_IMG_LIBJPEG=${QL_FEAT_IMG_LIBJPEG}
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/test/assets/gen_assets.cmake)
    endif()
endif()

    # ---- benchmark 回归 ----
    #
    # 每个维度只跑 0.05 s（跑完 8 个维度约 0.4 s），然后自检"最后一帧不是空白"。
    # 这条不是性能门槛（CI 机器抖动会让 FPS 断言天天红），而是**功能门槛**：
    # 场景被改坏、渲染管线静默画不出东西时，它会立刻失败。
    #
    # 想在本机看性能门槛：bench --backend cpu --offscreen（人工读表）。
    if(QLGL_BUILD_BENCHMARK)
        add_test(NAME test_bench_check
                 COMMAND bench --backend cpu --offscreen --seconds 0.05 --check)
        set_tests_properties(test_bench_check PROPERTIES TIMEOUT 120)
    endif()

# 重新生成类型 id 表：cmake --build build --target qlgen
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_custom_target(qlgen
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tools/qlgen/qlgen.py
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "扫描 src/**/*.c 重新生成类型 id 表"
    )
endif()

# ---- example/：基本例程（每个文件夹都是一个完整可运行的程序） ----
if(QLGL_BUILD_EXAMPLES)
    add_subdirectory(example)
endif()

# ---- benchmark/：可视化性能基准（CPU / GL 两个后端，同一场景） ----
if(QLGL_BUILD_BENCHMARK)
    add_subdirectory(benchmark)
endif()

# ---- 文档站：doc/**/*.md → doc/html/*.html（需要 python3-markdown） ----
if(Python3_Interpreter_FOUND)
    add_custom_target(doc_html
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/doc/gen_html.py
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "生成 HTML 文档到 doc/html/"
        VERBATIM)
endif()

# ---- 安装与打包（M7）：cmake --install + find_package(qlgl) + pkg-config ----
#
# 目标：别人的工程里三行就能用上 ——
#     find_package(qlgl REQUIRED)
#     target_link_libraries(app PRIVATE qlgl::qlgl)
# 或者非 CMake 的工程：
#     pkg-config --cflags --libs qlgl
#
# 说明：能力开关（`QL_FEAT_*` / `QLGL_ENABLE_*`）**必须**随包导出，且两条消费
# 路径（`qlglTargets.cmake` 与 `qlgl.pc`）必须是同一份值：
#   - 头文件里有 `#error` 守卫（如 `QL_FEAT_CSS_FONT_STACK=1` 要求 FreeType）；
#   - 它们还决定结构体布局，调用方看到的宏与库里不一致就会读错位。
# 所以 `target_compile_definitions(qlgl PUBLIC ...)` 是唯一来源：
# CMake 侧由导出文件自动带上，pkg-config 侧在文件末尾从
# `INTERFACE_COMPILE_DEFINITIONS` 读出来写进 `Cflags`。
install(TARGETS qlgl
        EXPORT qlglTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/qlgl
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.h")

# 官方 Widget Kit：libqlkit.a + <ql_kit.h>，导出为 qlgl::qlkit。
if(TARGET qlkit)
    install(TARGETS qlkit
            EXPORT qlglTargets
            ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
            LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
            RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit.h
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    # 生成式 typed API：<qlgl/widgets/button_api.h> ...
    install(FILES ${QL_KIT_API_HEADERS}
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/qlgl/widgets)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit.h
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/qlgl/widgets)
    install(FILES
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit_light.css
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit_dark.css
            ${CMAKE_CURRENT_SOURCE_DIR}/widgets/ql_kit_high_contrast.css
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/qlgl/theme)
    install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/widgets/icons/
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/qlgl/icons
            FILES_MATCHING PATTERN "*.svg")
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/catalog/widgets.json
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/qlgl
            RENAME catalog.json)
endif()

# 构建期工具：manifest 生成器。消费方通过 qlglConfig.cmake 拿到它的路径。
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/tools/qlwidget/qlwidget.py
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/qlgl/tools)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/cmake/QLWidgetPackage.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/qlgl
        RENAME qlglWidget.cmake)

# 宿主工具：构建期把 HTML/CSS 编成 C（目标机不需要它）
if(TARGET qltext)
    install(TARGETS qltext RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
if(TARGET qlsvg)
    install(TARGETS qlsvg RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
if(TARGET qlsvgprobe)
    install(TARGETS qlsvgprobe RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

install(EXPORT qlglTargets
        FILE qlglTargets.cmake
        NAMESPACE qlgl::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/qlgl)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/qlglConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)

# 导出的 target 里有 imported target（PkgConfig::QL_EGL / X11::X11 …），
# 消费方的 CMake **必须**先把它们找出来，否则 include(qlglTargets.cmake) 会报
# "target was not found"。所以 config 文件里按"这份构建到底链了谁"补上依赖。
set(QLGL_CONFIG_DEPS "include(CMakeFindDependencyMacro)\n")
string(APPEND QLGL_CONFIG_DEPS "find_dependency(Threads)\n")
if(QLGL_ENABLE_GL_FLAG OR WAYLAND_CLIENT_FOUND)
    string(APPEND QLGL_CONFIG_DEPS "find_dependency(PkgConfig)\n")
endif()
if(QLGL_ENABLE_GL_FLAG)
    string(APPEND QLGL_CONFIG_DEPS "pkg_check_modules(QL_EGL IMPORTED_TARGET egl)\n")
    string(APPEND QLGL_CONFIG_DEPS "pkg_check_modules(QL_GLES IMPORTED_TARGET glesv2)\n")
endif()
if(WAYLAND_CLIENT_FOUND)
    string(APPEND QLGL_CONFIG_DEPS
        "pkg_check_modules(WAYLAND_CLIENT IMPORTED_TARGET wayland-client)\n")
endif()
# Wayland 的 GPU 路径链的是 wl_egl_window：导出文件里有 PkgConfig::WAYLAND_EGL，
# 消费方不把它找出来就会在 include(qlglTargets.cmake) 处报 "target was not found"
if(WAYLAND_EGL_FOUND)
    string(APPEND QLGL_CONFIG_DEPS
        "pkg_check_modules(WAYLAND_EGL IMPORTED_TARGET wayland-egl)\n")
endif()
if(QLGL_FREETYPE_ENABLED)
    string(APPEND QLGL_CONFIG_DEPS "find_dependency(Freetype)\n")
endif()
if(QLGL_MEDIA_ENABLED)
    string(APPEND QLGL_CONFIG_DEPS
        "pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libavutil libswresample libswscale)\n")
endif()
if(QLGL_BUILD_JPEG AND JPEG_FOUND)
    string(APPEND QLGL_CONFIG_DEPS "find_dependency(JPEG)\n")
endif()
if(QLGL_BUILD_X11 AND X11_FOUND)
    string(APPEND QLGL_CONFIG_DEPS "find_dependency(X11)\n")
endif()
# 从 <prefix>/<libdir>/cmake/qlgl 回到 prefix；libdir 可能是 lib、lib64 或多架构
# 目录，所以相对层数在配置期算，不能写死 ../../..
# 注意：不能拿 "/" 当根——Windows 上它没有盘符，file(RELATIVE_PATH) 会直接报
# "must be passed a full path"。用一个临时的绝对前缀算出同样的相对层数。
set(_qlgl_prefix_probe "${CMAKE_CURRENT_BINARY_DIR}/_qlgl_prefix_probe")
file(RELATIVE_PATH QLGL_PREFIX_REL
     "${_qlgl_prefix_probe}/${CMAKE_INSTALL_LIBDIR}/cmake/qlgl"
     "${_qlgl_prefix_probe}")
unset(_qlgl_prefix_probe)
string(APPEND QLGL_CONFIG_DEPS
    "include(\"\${CMAKE_CURRENT_LIST_DIR}/qlglTargets.cmake\")\n")
string(APPEND QLGL_CONFIG_DEPS
    "get_filename_component(QLGL_PREFIX \"\${CMAKE_CURRENT_LIST_DIR}/${QLGL_PREFIX_REL}\" ABSOLUTE)\n")
string(APPEND QLGL_CONFIG_DEPS
    "set(QLGL_WIDGET_TOOL \"\${QLGL_PREFIX}/${CMAKE_INSTALL_DATAROOTDIR}/qlgl/tools/qlwidget.py\")\n")
string(APPEND QLGL_CONFIG_DEPS
    "include(\"\${CMAKE_CURRENT_LIST_DIR}/qlglWidget.cmake\")\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/qlglConfig.cmake "${QLGL_CONFIG_DEPS}")
install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/qlglConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/qlglConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/qlgl)

# pkg-config：链接依赖要跟着"这份构建到底链了谁"走
if(WIN32)
    set(QL_PC_LIBS "")
else()
    set(QL_PC_LIBS "-lm")
endif()
if(WIN32 AND QLGL_BUILD_WIN32)
    set(QL_PC_LIBS "${QL_PC_LIBS} -luser32 -lgdi32 -limm32")
endif()
if(WIN32 AND QLGL_BUILD_DWRITE)
    set(QL_PC_LIBS "${QL_PC_LIBS} -ldwrite -lole32")
endif()
if(QLGL_BUILD_THORVG AND NOT MSVC)
    if(APPLE)
        set(QL_PC_LIBS "${QL_PC_LIBS} -lc++")
    else()
        set(QL_PC_LIBS "${QL_PC_LIBS} -lstdc++")
    endif()
endif()
if(QLGL_FREETYPE_ENABLED)
    set(QL_PC_LIBS "${QL_PC_LIBS} -lfreetype")
endif()
if(QLGL_BUILD_JPEG AND JPEG_FOUND)
    set(QL_PC_LIBS "${QL_PC_LIBS} -ljpeg")
endif()
if(QLGL_MEDIA_ENABLED)
    # 静态消费方要一次链完：FFmpeg 四个库 + pthread（老 glibc 需要）
    set(QL_PC_LIBS "${QL_PC_LIBS} -lavformat -lavcodec -lavutil -lswresample -lswscale -lpthread")
endif()
if(QLGL_ENABLE_GL_FLAG)
    set(QL_PC_LIBS "${QL_PC_LIBS} -lEGL -lGLESv2")
endif()
# 窗口后端：静态库按需拉取对象文件，但 pkg-config 的调用方通常一次链完，
# 所以把它们的库名也写上（没装这些 -dev 包的机器会在链接期明确报错）。
if(QLGL_BUILD_X11 AND X11_FOUND)
    set(QL_PC_LIBS "${QL_PC_LIBS} -lX11")
    if(X11_Xext_FOUND)
        set(QL_PC_LIBS "${QL_PC_LIBS} -lXext")
    endif()
endif()
if(WAYLAND_CLIENT_FOUND)
    set(QL_PC_LIBS "${QL_PC_LIBS} -lwayland-client")
    # GPU 路径要用 wl_egl_window：静态库的链接方必须一起给
    if(WAYLAND_EGL_FOUND)
        set(QL_PC_LIBS "${QL_PC_LIBS} -lwayland-egl")
    endif()
endif()
if(QL_CFG_HAVE_DLOPEN_PC)
    set(QL_PC_LIBS "${QL_PC_LIBS}")
elseif(UNIX)
    set(QL_PC_LIBS "${QL_PC_LIBS} -ldl")
endif()
# 能力宏必须带给 pkg-config 的消费者：头文件里有 `#if QL_FEAT_*` 与
# `#error` 守卫（例如 `QL_FEAT_CSS_FONT_STACK=1` 要求 `QLGL_ENABLE_FREETYPE=1`），
# 而且这些宏还决定结构体布局。少了它们，消费方要么直接 `#error`，要么编译过后
# 与库看到的结构体尺寸不一致。
#
# 取值**只有一个来源**：直接读 target 的 `INTERFACE_COMPILE_DEFINITIONS`
# （与 CMake 导出路径 `qlglTargets.cmake` 完全同一份），不在这里重抄一遍，
# 否则以后新增一个开关就会漏。
get_target_property(_ql_pc_iface_defs qlgl INTERFACE_COMPILE_DEFINITIONS)
set(QL_PC_DEFS "")
if(_ql_pc_iface_defs)
    foreach(_d IN LISTS _ql_pc_iface_defs)
        string(APPEND QL_PC_DEFS " -D${_d}")
    endforeach()
endif()

# 用 `${pcfiledir}` 相对定位，这样 `cmake --install --prefix <任意目录>` 之后
# 不用重新生成 .pc（否则里面写死的 prefix 会指向 configure 时的默认路径）。
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/qlgl.pc
"prefix=\${pcfiledir}/../..
exec_prefix=\${prefix}
libdir=\${pcfiledir}/..
includedir=\${prefix}/${CMAKE_INSTALL_INCLUDEDIR}

Name: qlgl
Description: CSS+HTML 的 GUI 库（HTML/CSS 编译成静态数据、CPU/GPU 双后端、可裁到 MCU）
Version: ${PROJECT_VERSION}
Cflags: -I\${includedir}${QL_PC_DEFS}
Libs: -L\${libdir} -lqlgl ${QL_PC_LIBS}
")
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/qlgl.pc
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)

if(TARGET qlkit)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/qlkit.pc
"prefix=\${pcfiledir}/../..
exec_prefix=\${prefix}
libdir=\${pcfiledir}/..
includedir=\${prefix}/${CMAKE_INSTALL_INCLUDEDIR}

Name: qlkit
Description: qlgl 官方 Widget Kit（25 个控件）
Version: ${PROJECT_VERSION}
Requires: qlgl = ${PROJECT_VERSION}
Cflags: -I\${includedir}
Libs: -L\${libdir} -lqlkit
")
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/qlkit.pc
            DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
endif()

message(STATUS "QLGL: 安装目标已就绪（cmake --install <build> --prefix /usr/local）")
