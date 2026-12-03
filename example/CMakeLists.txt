# 基本例程：**每个例程一个文件夹**，一个文件夹就是一个完整可运行的程序，
# 从 01 开始逐级加一点东西。
#
#   example/01_window/
#     main.c         程序（40~160 行，只讲自己那一件事）
#     index.html     界面的结构
#     style.css      界面的样式
#
# 这样拆的理由：HTML/CSS 单独成文件才好编辑（有高亮、有格式化），也才好直接喂给
# 构建期编译工具：
#
#   python3 tools/qltext/qltext.py cc --html example/01_window/index.html \
#                                     --css  example/01_window/style.css \
#                                     --name demo --out build/
#
# 例程是**给 PC 上直接跑的**，所以 main.c 里读的是文件路径而不是内嵌字符串
# （`ex_load_ui("index.html", "style.css")`，见 common.h）。
#
#   cmake -S . -B build && cmake --build build -j
#   ./build/example/example_01_window                      # 打开窗口
#   ./build/example/example_38_liquid_glass photo.jpg      # 图片例程只收一个文件
#   ./build/example/example_45_video_player clip.mp4       # 视频例程只收一个文件
#
# 只需要其中某个：cmake --build build --target example_01_window
# 完全不要例程：cmake -S . -B build -DQLGL_BUILD_EXAMPLES=OFF

set(QL_EXAMPLES
    00_hello
    01_window
    02_text
    03_layout
    04_interaction
    05_animation
    06_theme
    07_player
    08_tags
    09_scroll
    10_input
    11_semantic
    12_text_block
    13_form
    14_css3
    15_backdrop
    16_css_units
    17_css_selectors
    18_css_paint
    19_css_text
    20_live_reload
    21_css_vars
    22_media
    23_calc
    24_b5
    25_b4
    26_css_states
    27_css_text2
    28_bg_image
    29_grid
    30_border_image
    31_filter
    32_transform
    33_table
    34_columns
    35_text_stack
    36_clip_filter
    37_touch
    38_liquid_glass
    39_pseudo_multi
    40_outline
    41_radius_pct
    42_translate_pct
    43_multi_window
    44_audio_player
    45_video_player
    46_svg_icon
    47_widget_kit
    48_widget_data
    49_m1_kit
    50_third_party_widget
    51_widget_gallery
    53_dynamic_list
    55_m2_kit
)

# 第三方 Widget 示例：manifest.json -> C 表 + behavior；不需要 qlkit。
if(Python3_Interpreter_FOUND)
    ql_widget_package(qlx_demo_rating
        MANIFESTS
            ${CMAKE_CURRENT_SOURCE_DIR}/50_third_party_widget/packages/rating/manifest.json
        SOURCES
            ${CMAKE_CURRENT_SOURCE_DIR}/50_third_party_widget/packages/rating/rating.c)
    target_include_directories(qlx_demo_rating PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/50_third_party_widget/packages/rating)
else()
    list(REMOVE_ITEM QL_EXAMPLES 50_third_party_widget)
endif()

# 47/48 依赖官方 Widget 包 widgets/ql_kit.c。这份工作区没有该目录时跳过，
# 避免一个缺失的包把整棵例程树拖成编译失败。
if(NOT TARGET qlkit)
    list(REMOVE_ITEM QL_EXAMPLES 47_widget_kit 48_widget_data 49_m1_kit
        51_widget_gallery)
endif()

foreach(e ${QL_EXAMPLES})
    # WIN32：在 Windows 上生成 GUI 子系统程序（`-mwindows`），双击/启动时
    # 不会额外弹一个黑色 cmd 控制台窗口。非 Windows 平台该关键字无效果；
    # printf 仍可用（重定向到文件/管道时照常工作）。
    add_executable(example_${e} WIN32 ${CMAKE_CURRENT_SOURCE_DIR}/${e}/main.c)
    target_link_libraries(example_${e} PRIVATE qlgl)
    if(e STREQUAL "50_third_party_widget" AND TARGET qlx_demo_rating)
        target_link_libraries(example_${e} PRIVATE qlx_demo_rating)
    endif()
    if((e STREQUAL "47_widget_kit" OR e STREQUAL "48_widget_data"
        OR e STREQUAL "49_m1_kit" OR e STREQUAL "51_widget_gallery"
        OR e STREQUAL "55_m2_kit") AND TARGET qlkit)
        target_link_libraries(example_${e} PRIVATE qlkit)
    endif()
    # 例程的 HTML/CSS 在源码目录里躺着（运行期读），把它编进程序当默认目录，
    # 这样 `./build/example/example_01_window` 从任何 cwd 启动都能找到 index.html。
    if(e STREQUAL "55_m2_kit")
        target_compile_definitions(example_${e} PRIVATE
            QL_KIT_THEME="${CMAKE_SOURCE_DIR}/widgets/ql_kit_light.css")
    endif()
    target_compile_definitions(example_${e} PRIVATE
        QL_EX_DIR="${CMAKE_CURRENT_SOURCE_DIR}/${e}"
        # 部分例程用 POSIX 文件/时钟接口；宏必须在任何头文件之前生效
        _POSIX_C_SOURCE=200809L)
    set_target_properties(example_${e} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/example)   # build/example/example_NN_xxx
endforeach()
