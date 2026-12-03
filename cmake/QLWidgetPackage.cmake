# 构建期 Widget 包：manifest.json -> C 表 + 静态库。
#
# 这个文件同时被两种场景 include：
#
#   1. qlgl 源码树内：顶层 CMakeLists.txt 在设置 QL_WIDGET_TOOL 后 include；
#   2. 安装后的消费方：qlglConfig.cmake 在设置 QLGL_WIDGET_TOOL 后 include。
#
# 用法：
#
#   ql_widget_package(<target>
#       MANIFESTS <a.json> [<b.json> ...]
#       [SOURCES <包自己的 C 行为> ...])
#
# 生成的 <stem>_manifest.c/.h 放在调用处的 binary dir；manifest 里的 c_name
# 决定 C 符号名，文件名只决定输出/包含名。
include_guard(GLOBAL)

function(ql_widget_package target)
    cmake_parse_arguments(ARG "" "" "MANIFESTS;SOURCES" ${ARGN})

    if(NOT ARG_MANIFESTS)
        message(FATAL_ERROR "ql_widget_package(${target}) 缺少 MANIFESTS")
    endif()

    if(NOT QL_WIDGET_TOOL)
        if(QLGL_WIDGET_TOOL)
            set(QL_WIDGET_TOOL "${QLGL_WIDGET_TOOL}")
        else()
            message(FATAL_ERROR
                "ql_widget_package(${target}) 找不到 qlwidget.py"
                "（QL_WIDGET_TOOL / QLGL_WIDGET_TOOL 均未设置）")
        endif()
    endif()

    if(NOT Python3_Interpreter_FOUND)
        find_package(Python3 COMPONENTS Interpreter QUIET)
    endif()
    if(NOT Python3_Interpreter_FOUND)
        message(FATAL_ERROR
            "ql_widget_package(${target}) 需要 Python3 运行 ${QL_WIDGET_TOOL}")
    endif()

    set(_gen_srcs)
    set(_gen_headers)
    set(_gen_api_headers)
    foreach(_json ${ARG_MANIFESTS})
        get_filename_component(_abs ${_json} ABSOLUTE)
        get_filename_component(_stem ${_abs} NAME_WE)
        # 第三方包通常叫 manifest.json：用所在目录名当输出前缀
        if(_stem STREQUAL "manifest")
            get_filename_component(_dir ${_abs} DIRECTORY)
            get_filename_component(_stem ${_dir} NAME)
        endif()
        set(_h ${CMAKE_CURRENT_BINARY_DIR}/${_stem}_manifest.h)
        set(_c ${CMAKE_CURRENT_BINARY_DIR}/${_stem}_manifest.c)
        set(_api ${CMAKE_CURRENT_BINARY_DIR}/${_stem}_api.h)
        add_custom_command(
            OUTPUT ${_h} ${_c} ${_api}
            COMMAND ${Python3_EXECUTABLE} ${QL_WIDGET_TOOL} manifest
                    ${_abs} --out ${CMAKE_CURRENT_BINARY_DIR}
                    --name ${_stem}
            DEPENDS ${_abs} ${QL_WIDGET_TOOL}
            COMMENT "生成 Widget manifest：${_stem}")
        list(APPEND _gen_srcs ${_c})
        list(APPEND _gen_headers ${_h} ${_api})
        list(APPEND _gen_api_headers ${_api})
    endforeach()

    add_library(${target} STATIC ${ARG_SOURCES} ${_gen_srcs} ${_gen_headers})
    target_include_directories(${target} PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>)
    if(TARGET qlgl::qlgl)
        target_link_libraries(${target} PUBLIC qlgl::qlgl)
    else()
        target_link_libraries(${target} PUBLIC qlgl)
    endif()

    if(NOT DEFINED QL_WARN_FLAGS)
        if(MSVC)
            set(_ql_widget_warn /W4 /utf-8)
        else()
            set(_ql_widget_warn -Wall -Wextra)
        endif()
    else()
        set(_ql_widget_warn ${QL_WARN_FLAGS})
    endif()
    target_compile_options(${target} PRIVATE ${_ql_widget_warn})

    # 让调用方（qlkit 安装）能拿到生成的 typed API 头
    set(QL_WIDGET_API_HEADERS "${_gen_api_headers}" PARENT_SCOPE)
endfunction()
